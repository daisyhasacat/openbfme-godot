// OpenBFME. GPL-3.0.
// The client's taint mask (GameClient/TaintMask.h, S-6111): W3DTaint's texel, fade and shader mode. The logic grid is
// GameLogic/System/TaintManager (lane TAINTAREA-1, test_taintarea1.cpp).

#include "doctest.h"

#include "GameClient/LogicSnapshot.h"
#include "GameClient/TaintMask.h"

#include <cstdint>
#include <vector>

TEST_CASE("taint view: W3DTaint::setTaintLevel's texel (BFME2 0x00073CC0) from GameData's TaintColor / ElvenWoodColor, and the bordered mask texture")
{
	TaintColors colors;
	colors.on = true;
	const float low[3] = { 120.0f / 255.0f, 90.0f / 255.0f, 80.0f / 255.0f };   // gamedata.ini TaintColor
	const float high[3] = { 70.0f / 255.0f, 120.0f / 255.0f, 50.0f / 255.0f };   // ElvenWoodColor
	for (int k = 0; k < 3; ++k)
	{
		colors.low[k] = low[k];
		colors.high[k] = high[k];
	}
	std::uint8_t t[4];
	TaintMask::texel(3, 1, 0x80, colors, t); // neutral: white, level in alpha
	CHECK(t[0] == 255);
	CHECK(t[1] == 255);
	CHECK(t[2] == 255);
	CHECK(t[3] == 0x80);
	TaintMask::texel(0, 0, 0, colors, t); // full taint at (0, 0): red +0.03 (x % 5, y % 2), green -0.02 (x % 3, y % 5), blue -0.03 (x % 2, y % 3)
	CHECK(t[0] == 127);
	CHECK(t[1] == 84);
	CHECK(t[2] == 72);
	CHECK(t[3] == 0);
	TaintMask::texel(1, 1, 0xFF, colors, t); // full elven wood at (1, 1): red -0.02, green +0.03, blue +0.02
	CHECK(t[0] == (std::uint8_t)(unsigned)((high[0] - 0.02f) * 255.0f));
	CHECK(t[1] == (std::uint8_t)(unsigned)((high[1] + 0.03f) * 255.0f));
	CHECK(t[2] == (std::uint8_t)(unsigned)((high[2] + 0.02f) * 255.0f));
	CHECK(t[3] == 0xFF);
	TaintView view;
	view.countX = 3;
	view.countY = 2;
	view.kinds = { 0x80, 0x80, 0x80, 0x80, 0, 0x80 };
	CHECK(TaintMask::anyPainted(view));
	std::vector<std::uint8_t> rgba;
	int w = 0, h = 0;
	TaintMask::build(view, colors, rgba, w, h);
	REQUIRE(w == 5);
	REQUIRE(h == 4);
	REQUIRE(rgba.size() == 5u * 4u * 4u);
	CHECK(rgba[3] == 0x80);                      // the border is neutral
	CHECK(rgba[((2 * 5) + 2) * 4 + 3] == 0);     // cell (1, 1) at texel (2, 2)
	TaintMask::texel(1, 1, 0, colors, t);
	CHECK(rgba[((2 * 5) + 2) * 4 + 0] == t[0]);
	view.kinds[4] = 0x80;
	CHECK_FALSE(TaintMask::anyPainted(view));
}

TEST_CASE("taint fade: BFME2 W3DTaintInterpolate byte steps and reversal")
{
	std::vector<std::uint8_t> target = {0, 255, 128}, displayed;
	CHECK(TaintMask::interpolate(target, displayed, 0));
	CHECK(displayed == std::vector<std::uint8_t>{128, 128, 128});
	CHECK_FALSE(TaintMask::interpolate(target, displayed, 15));
	CHECK(TaintMask::interpolate(target, displayed, 16));
	CHECK(displayed == std::vector<std::uint8_t>{127, 129, 128});
	CHECK(TaintMask::interpolate(target, displayed, 1000));
	CHECK(displayed == std::vector<std::uint8_t>{63, 193, 128});
	target = {255, 0, 128};
	CHECK(TaintMask::interpolate(target, displayed, 10000));
	CHECK(displayed == std::vector<std::uint8_t>{191, 65, 128});
	CHECK(TaintMask::interpolate(target, displayed, 2000));
	CHECK(displayed == target);
	CHECK_FALSE(TaintMask::interpolate(target, displayed, 16));
}

TEST_CASE("taint shader mask: BFME2 mode above zero keeps texture colour untinted")
{
	TaintColors colors;
	colors.shaderTerrain = true;
	colors.low[0] = 0.2f;
	colors.high[1] = 0.3f;
	for (int level : {0, 64, 128, 192, 255})
	{
		std::uint8_t texel[4];
		TaintMask::texel(0, 0, level, colors, texel);
		CHECK(texel[0] == 255);
		CHECK(texel[1] == 255);
		CHECK(texel[2] == 255);
		CHECK(texel[3] == level);
	}
}
