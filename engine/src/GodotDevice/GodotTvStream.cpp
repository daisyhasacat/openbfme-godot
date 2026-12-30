// OpenBFME. GPL-3.0.
#include "GodotDevice/GodotTvStream.h"

#include <godot_cpp/classes/audio_server.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_joypad_button.hpp>
#include <godot_cpp/classes/input_event_joypad_motion.hpp>
#include <godot_cpp/classes/rendering_device.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <atomic>
#include <cstring>

#ifdef OPENBFME_TV_STREAM
#include <nxtv.h>
#endif

using namespace godot;

namespace
{
bool s_hidden = false;
bool s_pads = false;
#ifdef OPENBFME_TV_STREAM
std::atomic<float> s_gain{ 1.0f }; // the Master bus's volume, which Godot applies after the bus's effects
std::atomic<int> s_mixRate{ 0 };
#endif
}

void TvStreamAudioInstance::_process(const void *p_src_buffer, AudioFrame *p_dst_buffer, int32_t p_frame_count)
{
	const AudioFrame *src = static_cast<const AudioFrame *>(p_src_buffer);
#ifdef OPENBFME_TV_STREAM
	const float gain = s_gain.load(std::memory_order_relaxed);
	int quiet = 0;
	for (int32_t at = 0; at < p_frame_count;)
	{
		float block[512][2];
		const int32_t n = p_frame_count - at < 512 ? p_frame_count - at : 512;
		for (int32_t i = 0; i < n; ++i)
		{
			block[i][0] = src[at + i].left * gain;
			block[i][1] = src[at + i].right * gain;
		}
		quiet = nxtv_audio(block[0], n, s_mixRate.load(std::memory_order_relaxed));
		at += n;
	}
	if (quiet)
	{
		std::memset(p_dst_buffer, 0, sizeof(AudioFrame) * (size_t)p_frame_count);
		return;
	}
#endif
	std::memcpy(p_dst_buffer, src, sizeof(AudioFrame) * (size_t)p_frame_count);
}

Ref<AudioEffectInstance> TvStreamAudio::_instantiate()
{
	Ref<TvStreamAudioInstance> instance;
	instance.instantiate();
	return instance;
}

void TvStream::_bind_methods()
{
	ClassDB::bind_static_method("TvStream", D_METHOD("is_available"), &TvStream::is_available);
	ClassDB::bind_static_method("TvStream", D_METHOD("is_watching"), &TvStream::is_watching);
	ClassDB::bind_static_method("TvStream", D_METHOD("is_window_hidden"), &TvStream::is_window_hidden);
	ClassDB::bind_static_method("TvStream", D_METHOD("has_controllers"), &TvStream::has_controllers);
	ClassDB::bind_method(D_METHOD("start", "title"), &TvStream::start);
}

bool TvStream::is_window_hidden() { return s_hidden; }
bool TvStream::has_controllers() { return s_pads; }

#ifndef OPENBFME_TV_STREAM

bool TvStream::is_available() { return false; }
bool TvStream::is_watching() { return false; }
void TvStream::setPointer(const Ref<Image> &, const Vector2 &) {}
String TvStream::start(const String &) { return "this build has no TV streaming (macOS builds made with OPENBFME_NXTV_ROOT have it)"; }
void TvStream::_notification(int) {}

#else

bool TvStream::is_available() { return true; }
bool TvStream::is_watching() { return nxtv_watching() != 0; }

void TvStream::setPointer(const Ref<Image> &image, const Vector2 &hot)
{
	if (image.is_null())
	{
		nxtv_cursor_image(nullptr, 0, 0, 0, 0);
		return;
	}
	ERR_FAIL_COND(image->get_format() != Image::FORMAT_RGBA8);
	const PackedByteArray px = image->get_data();
	nxtv_cursor_image(px.ptr(), image->get_width(), image->get_height(), (int)hot.x, (int)hot.y);
}

String TvStream::start(const String &title)
{
	if (m_running)
	{
		return String();
	}
	if (!is_inside_tree())
	{
		return "the node is not in the tree";
	}
	if (DisplayServer::get_singleton()->get_name() != String("macOS"))
	{
		return "there is no window to stream";
	}
	RenderingDevice *rd = RenderingServer::get_singleton()->get_rendering_device();
	if (!rd || RenderingServer::get_singleton()->get_current_rendering_driver_name() != String("metal"))
	{
		return "the picture can be sent from Godot's Metal renderer only";
	}
	const CharString utf8 = title.utf8();
	nxtv_config config = {};
	config.game = utf8.get_data();
	config.user = this;
	config.watching = &TvStream::watchingChanged;
	if (!nxtv_start(&config))
	{
		return "the sender did not start";
	}
	s_mixRate = (int)AudioServer::get_singleton()->get_mix_rate();
	updateGain();
	Ref<TvStreamAudio> effect;
	effect.instantiate();
	AudioServer::get_singleton()->add_bus_effect(0, effect);
	RenderingServer::get_singleton()->connect("frame_post_draw", callable_mp(this, &TvStream::sendFrame));
	set_process_mode(PROCESS_MODE_ALWAYS);
	set_process(true);
	set_process_priority(2147483647); // after every other node: the frame drawn from here has their work
	m_running = true;
	return String();
}

void TvStream::watchingChanged(void *self, int on)
{
	static_cast<TvStream *>(self)->setHidden(on != 0);
}

void TvStream::setHidden(bool on)
{
	void *window = (void *)DisplayServer::get_singleton()->window_get_native_handle(DisplayServer::WINDOW_HANDLE, get_window()->get_window_id());
	const bool hidden = nxtv_hide_window(window, on) != 0;
	UtilityFunctions::print(on ? "TV STREAM a TV is watching" : "TV STREAM no TV is watching");
	if (on)
	{
		callable_mp(this, &TvStream::refocus).call_deferred(); // the player is at the TV, whatever app this computer has in front
	}
	if (hidden == s_hidden)
	{
		return;
	}
	s_hidden = hidden;
	// Hidden, the frames are drawn from here, without the display: Godot stops drawing a window it cannot see, and the display's clock is not the TV's
	RenderingServer::get_singleton()->set_render_loop_enabled(!hidden);
	Engine *engine = Engine::get_singleton();
	if (hidden)
	{
		m_maxFps = engine->get_max_fps();
	}
	else
	{
		useOwnSize();
		if (engine->get_max_fps() == 0)
		{
			engine->set_max_fps(m_maxFps);
		}
	}
}

// Hidden, the picture has the TV's size and shape, whatever the window's are: the root window draws at a fixed size, as it does for the display option "resolution"
void TvStream::useTvSize()
{
	int width = 0;
	int height = 0;
	if (!nxtv_size(&width, &height))
	{
		return;
	}
	Window *root = get_tree()->get_root();
	const Vector2i size(width, height);
	if (m_tvSized && size == m_tvSize && root->get_content_scale_size() == size && root->get_content_scale_mode() == Window::CONTENT_SCALE_MODE_VIEWPORT)
	{
		return;
	}
	// Set for the first time, or the display options changed it meanwhile: then theirs is what comes back afterwards
	if (!m_tvSized || root->get_content_scale_size() != m_tvSize)
	{
		m_ownSize = root->get_content_scale_size();
		m_ownMode = root->get_content_scale_mode();
		m_ownAspect = root->get_content_scale_aspect();
	}
	m_tvSized = true;
	m_tvSize = size;
	root->set_content_scale_aspect(Window::CONTENT_SCALE_ASPECT_KEEP);
	root->set_content_scale_size(size);
	root->set_content_scale_mode(Window::CONTENT_SCALE_MODE_VIEWPORT);
}

void TvStream::useOwnSize()
{
	if (!m_tvSized)
	{
		return;
	}
	m_tvSized = false;
	Window *root = get_tree()->get_root();
	root->set_content_scale_mode(m_ownMode);
	root->set_content_scale_size(m_ownSize);
	root->set_content_scale_aspect(m_ownAspect);
}

void TvStream::refocus()
{
	if (nxtv_watching() && is_inside_tree())
	{
		get_tree()->get_root()->propagate_notification(NOTIFICATION_APPLICATION_FOCUS_IN);
	}
}

void TvStream::updateGain() const
{
	const AudioServer *audio = AudioServer::get_singleton();
	s_gain.store(audio->is_bus_mute(0) ? 0.0f : (float)UtilityFunctions::db_to_linear(audio->get_bus_volume_db(0)), std::memory_order_relaxed);
}

void TvStream::updatePads()
{
	Input *input = Input::get_singleton();
	s_pads = false;
	for (int i = 0; i < kPads; ++i)
	{
		nxtv_pad pad;
		nxtv_get_pad(i, &pad);
		const int device = kFirstDevice + i;
		const bool connected = pad.connected != 0;
		s_pads |= connected;
		if (connected && !m_connected[(size_t)i])
		{
			input->emit_signal("joy_connection_changed", device, true);
		}
		// a controller that is gone has the state of one at rest, so its buttons are released before it disappears
		const TvPad::State now = TvPad::fromTv(pad.buttons, pad.lx, pad.ly, pad.rx, pad.ry, pad.lt, pad.rt);
		for (const TvPad::Change &change : TvPad::changes(m_pads[(size_t)i], now))
		{
			if (change.axis)
			{
				Ref<InputEventJoypadMotion> event;
				event.instantiate();
				event->set_device(device);
				event->set_axis((JoyAxis)change.index);
				event->set_axis_value(change.value);
				input->parse_input_event(event);
			}
			else
			{
				Ref<InputEventJoypadButton> event;
				event.instantiate();
				event->set_device(device);
				event->set_button_index((JoyButton)change.index);
				event->set_pressed(change.value != 0.0f);
				event->set_pressure(change.value);
				input->parse_input_event(event);
			}
		}
		m_pads[(size_t)i] = now;
		if (!connected && m_connected[(size_t)i])
		{
			input->flush_buffered_events();
			input->emit_signal("joy_connection_changed", device, false);
		}
		m_connected[(size_t)i] = connected;
	}
}

void TvStream::drawFrame()
{
	if (!s_hidden)
	{
		return;
	}
	useTvSize();
	Engine::get_singleton()->set_max_fps(0); // the TV's clock below is the limit; the game's options may set theirs again
	RenderingServer::get_singleton()->force_draw(false, get_process_delta_time());
	nxtv_pace();
}

void TvStream::sendFrame()
{
	if (!nxtv_watching())
	{
		return;
	}
	Window *root = get_tree()->get_root();
	RenderingServer *server = RenderingServer::get_singleton();
	RenderingDevice *rd = server->get_rendering_device();
	const RID texture = server->texture_get_rd_texture(server->viewport_get_texture(root->get_viewport_rid()));
	const uint64_t metal = texture.is_valid() ? rd->get_driver_resource(RenderingDevice::DRIVER_RESOURCE_TEXTURE, texture, 0) : 0;
	const uint64_t queue = rd->get_driver_resource(RenderingDevice::DRIVER_RESOURCE_COMMAND_QUEUE, RID(), 0);
	if (!metal || !queue)
	{
		if (!m_failedFrame)
		{
			UtilityFunctions::push_error("TV stream: Godot gave no Metal texture or queue for the picture");
		}
		m_failedFrame = true;
		return;
	}
	const Vector2 view = root->get_visible_rect().size;
	const Vector2i window = DisplayServer::get_singleton()->window_get_size(root->get_window_id());
	const Vector2i size = root->get_texture()->get_size();
	const Input::MouseMode mode = Input::get_singleton()->get_mouse_mode();
	if (view.x > 0 && view.y > 0 && window.x > 0)
	{
		const Vector2 at = root->get_mouse_position() / view * Vector2(size);
		const float scale = DisplayServer::get_singleton()->screen_get_scale(root->get_current_screen()) * (float)size.x / (float)window.x;
		nxtv_cursor_at(at.x, at.y, scale, mode == Input::MOUSE_MODE_VISIBLE || mode == Input::MOUSE_MODE_CONFINED);
	}
	// Godot committed the frame to this queue just before the signal, so the copy comes after it
	nxtv_frame_on_queue((void *)(uintptr_t)queue, (void *)(uintptr_t)metal);
}

void TvStream::_notification(int what)
{
	if (!m_running)
	{
		return;
	}
	switch (what)
	{
		case NOTIFICATION_PROCESS:
			updateGain();
			drawFrame();
			updatePads(); // after the wait for the TV: the next frame, which starts now, gets the newest state
			break;
		case NOTIFICATION_APPLICATION_FOCUS_OUT:
			callable_mp(this, &TvStream::refocus).call_deferred();
			break;
		case NOTIFICATION_EXIT_TREE:
			m_running = false;
			nxtv_stop();
			break;
		default:
			break;
	}
}

#endif
