// OpenBFME tests of the TV controllers' translation into Godot's joypad events. GPL-3.0.

#include "doctest.h"

#include "GodotDevice/TvPad.h"

TEST_CASE("TvPad: every button of the TV's controller is Godot's button at that place")
{
	const int expected[14] = { 0 /*A*/, 1 /*B*/, 2 /*X*/, 3 /*Y*/, 9 /*LB*/, 10 /*RB*/, 7 /*L3*/, 8 /*R3*/, 6 /*start*/, 4 /*back*/, 13 /*left*/, 11 /*up*/, 14 /*right*/, 12 /*down*/ };
	for (int i = 0; i < 14; ++i)
	{
		const std::vector<TvPad::Change> c = TvPad::changes({}, TvPad::fromTv(1u << i, 0, 0, 0, 0, 0, 0));
		REQUIRE(c.size() == 1);
		CHECK_FALSE(c[0].axis);
		CHECK(c[0].index == expected[i]);
		CHECK(c[0].value == 1.0f);
	}
}

TEST_CASE("TvPad: sticks point down in Godot, and only what changed is reported")
{
	const TvPad::State a = TvPad::fromTv(1, 0.5f, 1.0f, 0, -1.0f, 0.25f, 1.0f);
	CHECK(a.axes == std::array<float, 6>{ 0.5f, -1.0f, 0, 1.0f, 0.25f, 1.0f });
	CHECK(TvPad::changes(a, a).empty());
	const std::vector<TvPad::Change> c = TvPad::changes(a, TvPad::fromTv(2, 0.5f, 1.0f, 0, -1.0f, 0.25f, 0));
	REQUIRE(c.size() == 3);
	CHECK(c[0].axis);
	CHECK(c[0].index == 5);
	CHECK(c[0].value == 0.0f);
	CHECK(c[1].index == 0);
	CHECK(c[1].value == 0.0f); // released before the next is pressed
	CHECK(c[2].index == 1);
	CHECK(c[2].value == 1.0f);
}
