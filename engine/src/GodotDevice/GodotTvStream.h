// OpenBFME. GPL-3.0.
// The game on an Apple TV on the local network, through nxnative's libnxtv (its dm/tvlib; docs/MACOS.md, "Playing on an Apple TV"): picture and sound out, the TV's controllers in as
// Godot joypad events. NOT RETAIL, presentation and input only. The class exists on every platform; is_available() is true only in macOS builds made with OPENBFME_NXTV_ROOT.
#pragma once

#include "GodotDevice/TvPad.h"

#include <godot_cpp/classes/audio_effect.hpp>
#include <godot_cpp/classes/audio_effect_instance.hpp>
#include <godot_cpp/classes/audio_frame.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <array>

namespace godot
{

// The last effect of the Master bus: hands the mix to the TV and leaves silence while one watches
class TvStreamAudioInstance : public AudioEffectInstance
{
	GDCLASS(TvStreamAudioInstance, AudioEffectInstance)

public:
	void _process(const void *p_src_buffer, AudioFrame *p_dst_buffer, int32_t p_frame_count) override;
	bool _process_silence() const override { return true; } // the TV's sound goes on through silence

protected:
	static void _bind_methods() {}
};

class TvStreamAudio : public AudioEffect
{
	GDCLASS(TvStreamAudio, AudioEffect)

public:
	Ref<AudioEffectInstance> _instantiate() override;

protected:
	static void _bind_methods() {}
};

class TvStream : public Node
{
	GDCLASS(TvStream, Node)

public:
	static bool is_available();
	static bool is_watching();
	static bool is_window_hidden(); // a TV shows the game and this computer does not
	static bool has_controllers();
	// The game's pointer, which the system draws and the picture lacks (GodotMouse). Null: none
	static void setPointer(const Ref<Image> &image, const Vector2 &hot);

	// Empty: running. Otherwise what is wrong
	String start(const String &title);

	void _notification(int what);

protected:
	static void _bind_methods();

private:
	static void watchingChanged(void *self, int on);
	void setHidden(bool hidden);
	void updatePads();
	void updateGain() const;
	void drawFrame();
	void useTvSize();
	void useOwnSize();
	void sendFrame();
	void refocus();

	static constexpr int kPads = 4;
	static constexpr int kFirstDevice = 8; // above the ids Godot gives to this computer's own controllers
	std::array<TvPad::State, kPads> m_pads;
	std::array<bool, kPads> m_connected = {};
	bool m_running = false;
	bool m_failedFrame = false;
	int m_maxFps = 0;
	// The game's own scaling of the root window, while it is replaced by the TV's size
	bool m_tvSized = false;
	Vector2i m_tvSize;
	Vector2i m_ownSize;
	Window::ContentScaleMode m_ownMode = Window::CONTENT_SCALE_MODE_DISABLED;
	Window::ContentScaleAspect m_ownAspect = Window::CONTENT_SCALE_ASPECT_KEEP;
};

}
