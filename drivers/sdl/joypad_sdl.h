/**************************************************************************/
/*  joypad_sdl.h                                                          */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#include "core/input/input.h"
#include "core/os/mutex.h"
#include "core/os/semaphore.h"
#include "core/os/thread.h"
#include "core/templates/local_vector.h"
#include "core/templates/safe_refcount.h"

typedef uint32_t SDL_JoystickID;

class JoypadSDL {
public:
	JoypadSDL();
	~JoypadSDL();

	Error initialize();
	void process_events();

private:
	// What the SDL side found when a device was attached, for the main thread to register it.
	struct Attached {
		SDL_JoystickID sdl_id;
		String name;
		StringName guid;
		Dictionary info;
		bool supports_force_feedback = false;
		bool supports_motion_sensors = false;
		bool has_light = false;
		int num_touchpads = 0;
		float motion_sensors_rate = 0.0f;
	};

	struct Event {
		enum Type {
			ATTACHED,
			REMOVED,
			AXIS,
			BUTTON,
			HAT,
			TOUCHPAD,
		};
		Type type;
		SDL_JoystickID sdl_id;
		int index = 0;
		int finger = 0;
		float value = 0.0f;
		bool pressed = false;
		Vector2 position;
	};

	struct Request {
		enum Type {
			RUMBLE,
			LIGHT,
			MOTION_SENSORS,
			CLOSE,
		};
		Type type;
		SDL_JoystickID sdl_id;
		uint16_t low_frequency = 0;
		uint16_t high_frequency = 0;
		uint32_t duration_ms = 0;
		Color color;
		bool enable = false;
	};

	struct Motion {
		SDL_JoystickID sdl_id;
		Vector3 accel;
		Vector3 gyro;
	};

	class Joypad : public Input::JoypadFeatures {
	public:
		JoypadSDL *owner = nullptr;
		bool attached = false;
		StringName guid;

		SDL_JoystickID sdl_instance_idx;

		bool supports_force_feedback = false;
		bool supports_motion_sensors = false;
		bool has_light = false;
		int num_touchpads = 0;
		uint64_t ff_effect_timestamp = 0;

		virtual bool has_joy_light() const override;
		virtual void set_joy_light(const Color &p_color) override;

		virtual bool has_joy_motion_sensors() const override;
		virtual void set_joy_motion_sensors_enabled(bool p_enable) override;

		virtual bool has_joy_vibration() const override;

		virtual int get_joy_num_touchpads() const override;
	};

	// Main thread state.
	Joypad joypads[Input::JOYPADS_MAX];
	HashMap<SDL_JoystickID, int> sdl_instance_id_to_joypad_id;
	LocalVector<Event> main_events;
	LocalVector<Attached> main_attached;
	LocalVector<Motion> main_motion;

	// Handed between the SDL side and the main thread. Only copies are made while holding the mutex,
	// never calls into Input or SDL.
	Mutex mutex;
	LocalVector<Event> events;
	LocalVector<Attached> attached;
	LocalVector<Request> requests;
	LocalVector<Motion> motion;

	// SDL side state.
	LocalVector<SDL_JoystickID> opened;
	LocalVector<SDL_JoystickID> motion_sensors_enabled;
	LocalVector<Event> sdl_events;
	LocalVector<Attached> sdl_attached;
	LocalVector<Request> sdl_requests;
	LocalVector<Motion> sdl_motion;

	void _push_request(const Request &p_request);
	Error _sdl_initialize();
	void _sdl_update();
	void _sdl_attach(SDL_JoystickID p_sdl_id);
	void _sdl_close(SDL_JoystickID p_sdl_id);
	void _sdl_set_motion_sensors_enabled(SDL_JoystickID p_sdl_id, bool p_enable);
	void _sdl_quit();

#ifdef WINDOWS_ENABLED
	// SDL on Windows pumps window messages to detect device changes, which can block for tens of
	// milliseconds, so all SDL calls run on this thread instead of the main loop.
	Thread thread;
	SafeFlag exit_thread;
	Semaphore initialized;
	Error init_error = OK;

	static void _thread_func(void *p_user);
#endif
};
