// OpenBFME. GPL-3.0.
// A TV controller's state turned into the changes Godot expects as joypad events (GodotTvStream.cpp). No Godot and no libnxtv here, so that the tests can run it.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace TvPad
{
constexpr int kButtons = 15; // Godot's JoyButton 0 .. 14 (JOY_BUTTON_A .. JOY_BUTTON_DPAD_RIGHT)
constexpr int kAxes = 6;     // Godot's JoyAxis 0 .. 5 (left x, y, right x, y, the triggers)

struct State
{
	std::uint32_t buttons = 0;             // bit n: JoyButton n
	std::array<float, kAxes> axes = {};    // Godot's directions: down is positive
};

struct Change
{
	bool axis;
	int index;
	float value; // a button: 0 or 1
};

// `buttons`: libnxtv's bits (nxtv.h NXTV_SOUTH ..); its sticks have up positive
inline State fromTv(std::uint32_t buttons, float lx, float ly, float rx, float ry, float lt, float rt)
{
	// nxtv.h's order: south, east, west, north, L1, R1, L3, R3, start, back, left, up, right, down
	static constexpr int joyButton[14] = { 0, 1, 2, 3, 9, 10, 7, 8, 6, 4, 13, 11, 14, 12 };
	State s;
	for (int i = 0; i < 14; ++i)
	{
		if (buttons >> i & 1)
		{
			s.buttons |= 1u << joyButton[i];
		}
	}
	s.axes = { lx, -ly, rx, -ry, lt, rt };
	return s;
}

inline std::vector<Change> changes(const State &before, const State &now)
{
	std::vector<Change> out;
	for (int i = 0; i < kAxes; ++i)
	{
		if (before.axes[(std::size_t)i] != now.axes[(std::size_t)i])
		{
			out.push_back({ true, i, now.axes[(std::size_t)i] });
		}
	}
	for (int i = 0; i < kButtons; ++i)
	{
		if ((before.buttons ^ now.buttons) >> i & 1)
		{
			out.push_back({ false, i, (float)(now.buttons >> i & 1) });
		}
	}
	return out;
}
}
