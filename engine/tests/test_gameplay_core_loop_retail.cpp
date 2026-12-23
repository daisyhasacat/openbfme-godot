// OpenBFME unit tests. GPL-3.0.
// The player's core loop, chained in one skirmish for each of the seven RotWK factions, through the messages the HUD sends (select, MSG_DOZER_CONSTRUCT,
// MSG_QUEUE_UNIT_CREATE, MSG_DO_MOVETO, MSG_DO_ATTACK_OBJECT): the builder puts up the faction's resource building and the income rises; it puts up the
// barracks, which trains its first unit; the unit walks where it is sent; the fortress recruits a hero, who joins the unit; on one order the two damage an
// enemy structure.
// Each step has its own deep test (test_build_construct, test_econ_retail, test_move_retail, test_play4_heroes_retail); this one catches a change that
// breaks the steps together (a selection the next order no longer reaches, a producer that never frees its builder, an income that stops after a build).
// Tolerances are wide on purpose: the failure each check guards is "nothing happened", not a frame count. Needs the retail install (SKIPs loudly).

#include "doctest.h"

#include "AISceneTestUtil.h"
#include "BuildTestUtil.h"

#include "Common/BuildAssistant.h"
#include "Common/Player.h"
#include "Common/PlayerHeroList.h"
#include "Common/PlayerTemplate.h"
#include "Common/Thing/ThingTemplate.h"
#include "GameClient/ControlBarCommands.h"
#include "GameLogic/BuildPlacement.h"
#include "GameLogic/Combat/CombatState.h"
#include "GameLogic/GameMessage.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/DozerAIUpdate.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Object/Object.h"
#include "GameLogic/ObjectTemplateInfo.h"

#include <cmath>
#include <algorithm>
#include <functional>
#include <initializer_list>
#include <string>

namespace
{
struct Faction
{
	const char *name;
	const char *resource; // test_econ_retail.cpp kFactions
	const char *barracks; // test_build_construct.cpp kBarracks
};
const Faction kFactions[] = {
	{ "FactionMen", "GondorFarm", "GondorBarracks" },
	{ "FactionElves", "ElvenMallornTree", "ElvenBarracks" },
	{ "FactionDwarves", "DwarvenMineShaft", "DwarfBarracks" },
	{ "FactionIsengard", "IsengardFurnace", "IsengardUrukPit" },
	{ "FactionMordor", "MordorSlaughterHouse", "MordorOrcPit" },
	{ "FactionWild", "WildMineShaft", "GoblinCave" },
	{ "FactionAngmar", "AngmarMill", "AngmarBarracks" },
};

constexpr int kFramesPerMinute = 300; // 5 logic frames a second (LiveGame::advance(0.2) per frame)

GameMessage selectMsg(int player, std::initializer_list<ObjectID> ids)
{
	GameMessage m(MSG_CREATE_SELECTED_GROUP, player);
	m.appendBooleanArgument(true);
	for (ObjectID id : ids)
	{
		m.appendObjectIDArgument(id);
	}
	return m;
}

GameMessage constructMsg(int player, const ThingTemplate &t, const Coord3D &at)
{
	GameMessage m(MSG_DOZER_CONSTRUCT, player);
	m.appendIntegerArgument((int)t.getTemplateID());
	m.appendLocationArgument(at);
	m.appendRealArgument(0.0f);
	return m;
}

// MSG_QUEUE_UNIT_CREATE, RotWK layout (RW 0x77A764): { byte fromBuildIndex, int templateId or hero index, int value30, byte batch, byte secondary }
GameMessage queueMsg(int player, bool heroIndex, int value)
{
	GameMessage m(MSG_QUEUE_UNIT_CREATE, player);
	m.appendBooleanArgument(heroIndex);
	m.appendIntegerArgument(value);
	m.appendIntegerArgument(-1);
	m.appendBooleanArgument(false);
	m.appendBooleanArgument(false);
	return m;
}

Object *startingStructure(LiveGame &live, const Player *player)
{
	Object *found = nullptr;
	for (const StartingBase::Placed &p : live.report().startingObjects)
	{
		Object *o = p.structure ? live.logic().findObjectByID(p.id) : nullptr;
		found = (o && o->getControllingPlayer() == player) ? o : found;
	}
	return found;
}

// `alive`: a builder's site is an inert phantom until the builder arrives (lane FBSIM-1), which counts as effectively dead
Object *newestOf(GameLogic &logic, const Player *player, const ThingTemplate &t, bool alive = true)
{
	Object *found = nullptr;
	for (Object *o = logic.getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() == player && o->getTemplate()->getFinalOverride() == &t && !(alive && o->isEffectivelyDead()))
		{
			found = o;
		}
	}
	return found;
}

// runs frames until `done` or `limit` frames; the frames it ran
int runUntil(GameLogic &logic, int limit, const std::function<bool()> &done)
{
	for (int f = 0; f < limit; ++f)
	{
		if (done())
		{
			return f;
		}
		logic.runLogicFrame();
	}
	return done() ? limit : -1;
}

// a legal site for `t` around `centre`, `from` .. `to` away
bool siteFor(GameLogic &logic, const Object &centre, const ThingTemplate &t, Object &builder, Player &player, float from, float to, Coord3D &out)
{
	for (float r = from; r <= to; r += 40.0f)
	{
		for (int k = 0; k < 24; ++k)
		{
			Coord3D c = *centre.getPosition();
			c.x += r * std::cos(k * 0.2617994f);
			c.y += r * std::sin(k * 0.2617994f);
			c.z = logic.getGroundHeight(c.x, c.y);
			if (BuildPlacement::isLocationLegalToBuild(logic, c, t, 0.0f, LLF_TERRAIN_RESTRICTIONS | LLF_NO_OBJECT_OVERLAP, &builder, &player) == LBC_OK)
			{
				out = c;
				return true;
			}
		}
	}
	return false;
}

// the builder's order for `t`; the finished structure, or null (with the reason in `why`)
Object *build(LiveGame &live, Player &player, Object &builder, const Object &centre, const ThingTemplate &t, std::string &why)
{
	GameLogic &logic = live.logic();
	Coord3D site;
	if (!siteFor(logic, centre, t, builder, player, 220.0f, 700.0f, site))
	{
		why = "no legal site for " + std::string(t.getName().c_str());
		return nullptr;
	}
	const int pi = player.getPlayerIndex();
	live.commands().append(selectMsg(pi, { builder.getID() }));
	live.commands().append(constructMsg(pi, t, site));
	logic.runLogicFrame();
	Object *s = newestOf(logic, &player, t, false);
	if (!s)
	{
		why = "the order made no " + std::string(t.getName().c_str());
		return nullptr;
	}
	const ObjectID id = s->getID();
	// the builder walks to the site (a phantom until it arrives, lane FBSIM-1), then it rises for its BuildTime
	const int frames = runUntil(logic, 6 * kFramesPerMinute, [&] {
		Object *o = logic.findObjectByID(id);
		return o && !o->isUnderConstruction() && o->getConstructionPercent() < 0.0f;
	});
	if (frames < 0)
	{
		why = std::string(t.getName().c_str()) + " never completed";
		return nullptr;
	}
	MESSAGE(std::string(t.getName().c_str()) << " complete after " << frames << " frames");
	return logic.findObjectByID(id);
}

bool isHorde(const ThingTemplate &t)
{
	const ObjectTemplateInfo info = ObjectTemplateInfoBuilder::build(*t.getFinalOverride());
	const int i = ObjectTemplateInfoBuilder::kindOfIndex("HORDE");
	return i >= 0 && MaskTest(info.kindOf, (unsigned)i);
}

// the unit the structure trains first: its first horde, else its first unit (Angmar's barracks offers only the AngmarThrallMaster at its first level)
const ThingTemplate *firstUnitOf(Object &structure)
{
	const CommandSet *set = TheCommandStore ? TheCommandStore->findCommandSet(structure.getCommandSetName()) : nullptr;
	const ThingTemplate *first = nullptr;
	for (int slot = 0; set && slot < CommandSet::MAX_BUTTONS; ++slot)
	{
		const CommandButton *b = set->getCommandButton(slot);
		const ThingTemplate *t = b && b->m_command == GUI_COMMAND_UNIT_BUILD ? b->getThingTemplate() : nullptr;
		if (t && BuildAssistant::canMakeUnit(structure, t, -1) == CANMAKE_OK)
		{
			if (isHorde(*t))
			{
				return t->getFinalOverride();
			}
			first = first ? first : t->getFinalOverride();
		}
	}
	return first;
}

std::string firstHeroOf(const PlayerTemplate &pt)
{
	for (const std::string &h : pt.m_buildableHeroesMP)
	{
		if (h != "CreateAHero") // the Create-a-Hero placeholder (S-852)
		{
			return h;
		}
	}
	return {};
}

float distance2D(const Coord3D &a, const Coord3D &b)
{
	return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y));
}

void playCoreLoop(starttest::Shared &s, const Faction &faction)
{
	INFO(std::string(faction.name));
	std::string error;
	buildtest::Game g;
	const char *foe = std::string(faction.name) == "FactionMen" ? "FactionMordor" : "FactionMen";
	REQUIRE_MESSAGE(buildtest::startGame(s, faction.name, foe, 6060, g, &error), error);
	LiveGame &live = *g.live;
	GameLogic &logic = live.logic();
	Player *player = live.players().findPlayerWithName(live.report().startSlotPlayers[0]);
	Player *enemy = live.players().findPlayerWithName(live.report().startSlotPlayers[1]);
	REQUIRE(player);
	REQUIRE(enemy);
	testutil::deferRoamingDefense(logic, enemy->getPlayerIndex()); // the Easy computer keeps its army home: no sortie meets the unit or the hero
	const int pi = player->getPlayerIndex();
	player->getMoney()->deposit(20000, false);
	Object *fortress = startingStructure(live, player);
	REQUIRE(fortress);
	auto lookup = [&](const char *name) {
		const ThingTemplate *t = logic.things().findTemplate(name);
		REQUIRE_MESSAGE(t, "no template " << std::string(name));
		return t->getFinalOverride();
	};
	const ThingTemplate *resourceT = lookup(faction.resource);
	const ThingTemplate *barracksT = lookup(faction.barracks);
	// the starting builder that offers both structures (the one job after the other)
	Object *builder = nullptr;
	for (Object *o = logic.getFirstObject(); o && !builder; o = o->getNextObject())
	{
		const bool offers = o->getControllingPlayer() == player && o->isKindOfName("DOZER") && dynamic_cast<DozerAIUpdate *>(o->getAIUpdateInterface()) &&
							BuildAssistant::canMakeUnit(*o, resourceT, -1) == CANMAKE_OK && BuildAssistant::canMakeUnit(*o, barracksT, -1) == CANMAKE_OK;
		builder = offers ? o : nullptr;
	}
	REQUIRE_MESSAGE(builder, "no starting builder offers " << std::string(faction.resource) << " and " << std::string(faction.barracks));
	const ObjectID builderId = builder->getID();

	// 1. economy: a minute's income with the starting base, then the same minute with the resource building added
	const auto incomeOverAMinute = [&] {
		const std::uint32_t before = player->getMoney()->countMoney();
		for (int f = 0; f < kFramesPerMinute; ++f)
		{
			logic.runLogicFrame();
		}
		return (long long)player->getMoney()->countMoney() - (long long)before;
	};
	const long long baseIncome = incomeOverAMinute();
	const std::uint32_t moneyBeforeFarm = player->getMoney()->countMoney();
	std::string why;
	Object *farm = build(live, *player, *builder, *fortress, *resourceT, why);
	REQUIRE_MESSAGE(farm, why);
	// tolerance: income keeps arriving while it is built, so the exact balance is not fixed; the failure is a building that was never charged
	CHECK(player->getMoney()->countMoney() < moneyBeforeFarm + 2000); // it was paid for (the minute's income cannot cover the difference)
	const long long farmIncome = incomeOverAMinute();
	MESSAGE(std::string(faction.name) << " income a minute: " << baseIncome << " with the starting base, " << farmIncome << " with " << std::string(faction.resource));
	// tolerance: the starting base's income differs by faction; the failure is money lost with nothing bought
	CHECK(baseIncome >= 0);
	// tolerance: the amount differs by faction and site (exact figures: test_econ_retail); the failure is a resource building that earns nothing
	CHECK(farmIncome > baseIncome); // the resource building earns (250 a minute: test_econ_retail)

	// 2. production: the same builder puts up the barracks, which trains its first unit
	builder = logic.findObjectByID(builderId);
	REQUIRE_MESSAGE(builder, "the builder did not survive its first job");
	Object *barracks = build(live, *player, *builder, *fortress, *barracksT, why);
	REQUIRE_MESSAGE(barracks, why);
	const ThingTemplate *unitT = firstUnitOf(*barracks);
	REQUIRE_MESSAGE(unitT, std::string(faction.barracks) << " offers no unit");
	live.commands().append(selectMsg(pi, { barracks->getID() }));
	live.commands().append(queueMsg(pi, false, (int)unitT->getTemplateID()));
	Object *unit = nullptr;
	const int trained = runUntil(logic, 4 * kFramesPerMinute, [&] {
		unit = newestOf(logic, player, *unitT);
		return unit != nullptr;
	});
	// tolerance: runUntil gives the frame it happened at, or -1 when it never did; the frame moves with every balance change
	REQUIRE_MESSAGE(trained >= 0, std::string(faction.barracks) << " never trained " << std::string(unitT->getName().c_str()));
	MESSAGE(std::string(faction.barracks) << " trained " << std::string(unitT->getName().c_str()) << " in " << trained << " frames");
	const ObjectID unitId = unit->getID();
	for (int f = 0; f < 50; ++f)
	{
		logic.runLogicFrame(); // out of the door (a horde gathers its members)
	}

	// 3. a move order: to the open ground between the bases (Evendim: start 0 at the west, start 4 at the east; test_play4_heroes_retail's spot)
	unit = logic.findObjectByID(unitId);
	REQUIRE(unit);
	Coord3D goal = *fortress->getPosition();
	goal.x += 900.0f;
	goal.z = logic.getGroundHeight(goal.x, goal.y);
	const float startDistance = distance2D(*unit->getPosition(), goal);
	live.commands().append(selectMsg(pi, { unitId }));
	GameMessage move(MSG_DO_MOVETO, pi);
	move.appendLocationArgument(goal);
	live.commands().append(move);
	const int walked = runUntil(logic, 4 * kFramesPerMinute, [&] {
		Object *u = logic.findObjectByID(unitId);
		return !u || (distance2D(*u->getPosition(), goal) < 120.0f && !u->getAIUpdateInterface()->isMoving());
	});
	unit = logic.findObjectByID(unitId);
	REQUIRE_MESSAGE(unit, std::string(unitT->getName().c_str()) << " died on the march");
	// tolerance: runUntil gives the frame it happened at, or -1 when it never did; the frame moves with every balance change
	CHECK_MESSAGE(walked >= 0, std::string(unitT->getName().c_str()) << " stopped " << distance2D(*unit->getPosition(), goal) << " from the goal (started " << startDistance << ")");
	MESSAGE(std::string(unitT->getName().c_str()) << " walked " << startDistance << " in " << walked << " frames");

	// 4. a hero recruited from the fortress
	const PlayerTemplate *pt = player->getPlayerTemplate();
	REQUIRE(pt);
	const std::string heroName = firstHeroOf(*pt);
	REQUIRE_MESSAGE(!heroName.empty(), std::string(faction.name) << " lists no multiplayer hero");
	const ThingTemplate *heroT = lookup(heroName.c_str());
	const int heroIndex = player->heroes().findIndex(*heroT, 0xFFFFFFFFu, 0);
	// tolerance: findIndex gives a list position, or -1 when there is no record; the position differs by faction
	REQUIRE_MESSAGE(heroIndex >= 0, heroName << " has no hero record");
	player->getMoney()->deposit(10000, false);
	bool queued = false;
	for (Object *o = logic.getFirstObject(); o && !queued; o = o->getNextObject())
	{
		ProductionUpdateInterface *pu = o->getControllingPlayer() == player && o->isKindOfName("STRUCTURE") ? o->getProductionUpdate() : nullptr;
		if (pu && pu->firstProduction() == nullptr)
		{
			live.commands().append(selectMsg(pi, { o->getID() }));
			live.commands().append(queueMsg(pi, true, heroIndex));
			logic.runLogicFrame();
			queued = pu->firstProduction() != nullptr;
		}
	}
	REQUIRE_MESSAGE(queued, "no structure of " << std::string(faction.name) << " recruits " << heroName);
	Object *hero = nullptr;
	const int recruited = runUntil(logic, 6 * kFramesPerMinute, [&] {
		hero = newestOf(logic, player, *heroT);
		return hero != nullptr;
	});
	// tolerance: runUntil gives the frame it happened at, or -1 when it never did; the frame moves with every balance change
	REQUIRE_MESSAGE(recruited >= 0, heroName << " was never made");
	MESSAGE(heroName << " recruited in " << recruited << " frames");
	const ObjectID heroId = hero->getID();

	// 5. the unit and the hero, gathered between the bases, attack an enemy structure on one order. The structure is placed beside them (as
	// test_play4_heroes_retail places its enemy horde): a march on the enemy's own castle is a fight whose outcome moves with every combat change, and a
	// player cannot order an attack on what the shroud hides (VIS-1, RW 0x82C167). Ordered straight from the fortress to a far point, the hero stops
	// after about 1800 (Evendim: AngmarHwaldar and DwarvenCaptainofDale, parked on a cell centre with no target): a long path out of the castle ends
	// early. Not this test's subject; the gathering order here is a short one
	live.commands().append(selectMsg(pi, { heroId }));
	GameMessage gather(MSG_DO_MOVETO, pi);
	gather.appendLocationArgument(goal);
	live.commands().append(gather);
	const int gathered = runUntil(logic, 4 * kFramesPerMinute, [&] {
		Object *h = logic.findObjectByID(heroId);
		return !h || (distance2D(*h->getPosition(), goal) < 150.0f && !h->getAIUpdateInterface()->isMoving());
	});
	REQUIRE_MESSAGE(logic.findObjectByID(heroId), heroName << " died on the way to the unit");
	// tolerance: runUntil gives the frame it happened at, or -1 when it never did; the frame moves with every balance change
	REQUIRE_MESSAGE(gathered >= 0, heroName << " never joined the unit between the bases");
	const char *enemyBarracks = std::string(foe) == "FactionMen" ? "GondorBarracks" : "MordorOrcPit";
	Coord3D at = goal;
	at.y += 350.0f;
	at.z = logic.getGroundHeight(at.x, at.y);
	Object *target = live.createObject(enemyBarracks, enemy->getPlayerIndex(), at, 0.0f, &error);
	REQUIRE_MESSAGE(target, error);
	const ObjectID targetId = target->getID();
	logic.runLogicFrame();
	REQUIRE_MESSAGE(logic.findObjectByID(targetId), "the enemy " << std::string(enemyBarracks) << " did not stay");
	const float targetHealth = target->getBodyModule()->getHealth();
	logic.combat().setAutoAcquireEnabled(false); // only the order makes them strike (in Battle stance some would take the structure on their own)
	live.commands().append(selectMsg(pi, { unitId, heroId }));
	GameMessage attack(MSG_DO_ATTACK_OBJECT, pi);
	attack.appendObjectIDArgument(targetId);
	live.commands().append(attack);
	float lowest = targetHealth;
	runUntil(logic, 2 * kFramesPerMinute, [&] {
		Object *t = logic.findObjectByID(targetId);
		lowest = t ? std::min(lowest, t->getBodyModule()->getHealth()) : 0.0f;
		return lowest < targetHealth;
	});
	MESSAGE(std::string(unitT->getName().c_str()) << " and " << heroName << " brought the enemy " << std::string(enemyBarracks) << " from " << targetHealth << " to " << lowest);
	// tolerance: the damage depends on the faction's unit and hero; the failure is an attack order that does none
	CHECK_MESSAGE(lowest < targetHealth, "the party never damaged the enemy " << std::string(enemyBarracks));
}
} // namespace

TEST_CASE("core loop retail: each faction builds its economy and barracks, trains a unit that moves on an order, recruits a hero, and attacks with both")
{
	OPENBFME_REQUIRE_START(s);
	for (const Faction &f : kFactions)
	{
		SUBCASE(f.name)
		{
			playCoreLoop(*s, f);
		}
	}
}

