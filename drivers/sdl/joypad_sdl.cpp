/**************************************************************************/
/*  joypad_sdl.cpp                                                        */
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

#include "joypad_sdl.h"

#ifdef SDL_ENABLED

#include "core/input/default_controller_mappings.h"
#include "core/os/os.h"
#include "core/variant/dictionary.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_joystick.h>

// Macro to skip the SDL joystick event handling if the device is an SDL gamepad, because
// there are separate events for SDL gamepads
#define SKIP_EVENT_FOR_GAMEPAD \
	if (SDL_IsGamepad(sdl_event.jdevice.which)) { \
		continue; \
	}

JoypadSDL::JoypadSDL() {
	for (Joypad &joy : joypads) {
		joy.owner = this;
	}
}

JoypadSDL::~JoypadSDL() {
#ifdef WINDOWS_ENABLED
	exit_thread.set();
	thread.wait_to_finish();
#else
	// Process any remaining input events
	process_events();
	_sdl_quit();
#endif
}

Error JoypadSDL::initialize() {
#ifdef WINDOWS_ENABLED
	thread.start(_thread_func, this);
	initialized.wait();
	if (init_error != OK) {
		return init_error;
	}
#else
	Error err = _sdl_initialize();
	if (err != OK) {
		return err;
	}
#endif

	// Make sure that we handle already connected joypads when the driver is initialized.
	process_events();

	print_verbose("SDL: Init OK!");
	return OK;
}

Error JoypadSDL::_sdl_initialize() {
	SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
	SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
	ERR_FAIL_COND_V_MSG(!SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD), FAILED, SDL_GetError());

	// Add Godot's mapping database from memory
	int i = 0;
	while (DefaultControllerMappings::mappings[i]) {
		String mapping_string = DefaultControllerMappings::mappings[i++];
		CharString data = mapping_string.utf8();
		SDL_IOStream *rw = SDL_IOFromMem((void *)data.ptr(), data.size());
		SDL_AddGamepadMappingsFromIO(rw, true);
	}
	return OK;
}

#ifdef WINDOWS_ENABLED
void JoypadSDL::_thread_func(void *p_user) {
	Thread::set_name("SDL joypads");
	JoypadSDL *joypad_sdl = static_cast<JoypadSDL *>(p_user);
	joypad_sdl->init_error = joypad_sdl->_sdl_initialize();
	if (joypad_sdl->init_error != OK) {
		joypad_sdl->initialized.post();
		return;
	}
	joypad_sdl->_sdl_update();
	joypad_sdl->initialized.post();

	while (!joypad_sdl->exit_thread.is_set()) {
		// Without a device only attaching has to be noticed. SDL's Windows driver itself rescans
		// 300 ms after the device notification, so 16 ms adds little to that.
		OS::get_singleton()->delay_usec(joypad_sdl->opened.is_empty() ? 16000 : 1000);
		joypad_sdl->_sdl_update();
	}
	joypad_sdl->_sdl_quit();
}
#endif

void JoypadSDL::process_events() {
	// Update rumble first for it to be applied when we handle SDL events
	for (int i = 0; i < Input::JOYPADS_MAX; i++) {
		Joypad &joy = joypads[i];
		if (joy.attached && joy.supports_force_feedback) {
			uint64_t timestamp = Input::get_singleton()->get_joy_vibration_timestamp(i);

			// Update the joypad rumble only if there was a new vibration request
			if (timestamp > joy.ff_effect_timestamp) {
				joy.ff_effect_timestamp = timestamp;

				Vector2 strength = Input::get_singleton()->get_joy_vibration_strength(i);
				// Invalid values for strength are filtered by Input::start_joy_vibration().

				float duration = Input::get_singleton()->get_joy_vibration_duration(i);
				Uint32 duration_ms = 0;
				if (duration < 0.0f) {
					continue; // Invalid duration.
				} else if (duration == 0.0f) {
					duration_ms = 0xFFFF; // SDL_MAX_RUMBLE_DURATION_MS
				} else {
					duration_ms = duration * 1000;
				}

				/*
					If the vibration was requested to start, SDL_RumbleJoystick will start it.
					If the vibration was requested to stop, strength and duration will be 0, so SDL will stop the rumble.

					Here strength.y goes first and then strength.x, because Input.get_joy_vibration_strength().x
					is vibration's weak magnitude (high frequency rumble), and .y is strong magnitude (low frequency rumble),
					SDL_RumbleJoystick takes low frequency rumble first and then high frequency rumble.

					Rumble strength goes from 0 to 0xFFFF.
				*/
				Request request;
				request.type = Request::RUMBLE;
				request.sdl_id = joy.sdl_instance_idx;
				request.low_frequency = static_cast<Uint16>(strength.y * UINT16_MAX);
				request.high_frequency = static_cast<Uint16>(strength.x * UINT16_MAX);
				request.duration_ms = duration_ms;
				_push_request(request);
			}
		}
	}

#ifndef WINDOWS_ENABLED
	_sdl_update();
#endif

	{
		MutexLock lock(mutex);
		SWAP(events, main_events);
		SWAP(attached, main_attached);
		SWAP(motion, main_motion);
	}

	uint32_t next_attached = 0;
	for (const Event &event : main_events) {
		// A new joypad was attached
		if (event.type == Event::ATTACHED) {
			const Attached &device = main_attached[next_attached++];
			int joy_id = Input::get_singleton()->get_unused_joy_id();
			if (joy_id == -1) {
				// There is no space for more joypads...
				print_error("A new joypad was attached but couldn't allocate a new id for it because joypad limit was reached.");
				Request request;
				request.type = Request::CLOSE;
				request.sdl_id = device.sdl_id;
				_push_request(request);
				continue;
			}

			joypads[joy_id].attached = true;
			joypads[joy_id].sdl_instance_idx = device.sdl_id;
			joypads[joy_id].supports_force_feedback = device.supports_force_feedback;
			joypads[joy_id].guid = device.guid;
			joypads[joy_id].supports_motion_sensors = device.supports_motion_sensors;
			joypads[joy_id].has_light = device.has_light;
			joypads[joy_id].num_touchpads = device.num_touchpads;

			sdl_instance_id_to_joypad_id.insert(device.sdl_id, joy_id);

			Input::get_singleton()->joy_connection_changed(
					joy_id,
					true,
					device.name,
					joypads[joy_id].guid,
					device.info);

			Input::get_singleton()->set_joy_features(joy_id, &joypads[joy_id]);

			if (joypads[joy_id].supports_motion_sensors) {
				Input::get_singleton()->set_joy_motion_sensors_rate(joy_id, device.motion_sensors_rate);
			}
			continue;
		}

		// An event for an attached joypad
		HashMap<SDL_JoystickID, int>::ConstIterator joy_id_it = sdl_instance_id_to_joypad_id.find(event.sdl_id);
		if (!joy_id_it) {
			continue;
		}
		int joy_id = joy_id_it->value;

		switch (event.type) {
			case Event::REMOVED:
				Input::get_singleton()->joy_connection_changed(joy_id, false, "");
				joypads[joy_id].attached = false;
				sdl_instance_id_to_joypad_id.erase(event.sdl_id);
				break;

			case Event::AXIS:
				Input::get_singleton()->joy_axis(joy_id, static_cast<JoyAxis>(event.index), event.value);
				break;

			case Event::BUTTON:
				Input::get_singleton()->joy_button(joy_id, static_cast<JoyButton>(event.index), event.pressed);
				break;

			case Event::HAT:
				Input::get_singleton()->joy_hat(joy_id, static_cast<HatMask>(event.index));
				break;

			case Event::TOUCHPAD:
				Input::get_singleton()->joy_touchpad(joy_id, event.index, event.finger, event.position, event.value, event.pressed);
				break;

			case Event::ATTACHED:
				break;
		}
	}
	main_events.clear();
	main_attached.clear();

	for (const Motion &sample : main_motion) {
		HashMap<SDL_JoystickID, int>::ConstIterator joy_id_it = sdl_instance_id_to_joypad_id.find(sample.sdl_id);
		if (joy_id_it) {
			Input::get_singleton()->joy_motion_sensors(joy_id_it->value, sample.accel, sample.gyro);
		}
	}
	main_motion.clear();
}

void JoypadSDL::_push_request(const Request &p_request) {
	MutexLock lock(mutex);
	requests.push_back(p_request);
}

void JoypadSDL::_sdl_update() {
	{
		MutexLock lock(mutex);
		SWAP(requests, sdl_requests);
	}
	for (const Request &request : sdl_requests) {
		switch (request.type) {
			case Request::RUMBLE:
				SDL_RumbleJoystick(SDL_GetJoystickFromID(request.sdl_id), request.low_frequency, request.high_frequency, request.duration_ms);
				break;
			case Request::LIGHT:
				SDL_SetJoystickLED(SDL_GetJoystickFromID(request.sdl_id), request.color.get_r8(), request.color.get_g8(), request.color.get_b8());
				break;
			case Request::MOTION_SENSORS:
				_sdl_set_motion_sensors_enabled(request.sdl_id, request.enable);
				break;
			case Request::CLOSE:
				_sdl_close(request.sdl_id);
				break;
		}
	}
	sdl_requests.clear();

	SDL_Event sdl_event;
	while (SDL_PollEvent(&sdl_event)) {
		// A new joypad was attached
		if (sdl_event.type == SDL_EVENT_JOYSTICK_ADDED) {
			_sdl_attach(sdl_event.jdevice.which);
			continue;
		}
		// An event for an attached joypad
		if (sdl_event.type < SDL_EVENT_JOYSTICK_AXIS_MOTION || sdl_event.type >= SDL_EVENT_FINGER_DOWN || !opened.has(sdl_event.jdevice.which)) {
			continue;
		}

		Event event;
		event.sdl_id = sdl_event.jdevice.which;
		switch (sdl_event.type) {
			case SDL_EVENT_JOYSTICK_REMOVED:
				event.type = Event::REMOVED;
				_sdl_close(event.sdl_id);
				break;

			case SDL_EVENT_JOYSTICK_AXIS_MOTION:
				SKIP_EVENT_FOR_GAMEPAD;

				event.type = Event::AXIS;
				event.index = sdl_event.jaxis.axis; // Godot joy axis constants are already intentionally the same as SDL's
				event.value = ((sdl_event.jaxis.value - SDL_JOYSTICK_AXIS_MIN) / (float)(SDL_JOYSTICK_AXIS_MAX - SDL_JOYSTICK_AXIS_MIN) - 0.5f) * 2.0f;
				break;

			case SDL_EVENT_JOYSTICK_BUTTON_UP:
			case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
				SKIP_EVENT_FOR_GAMEPAD;

				// Some devices report pressing buttons with indices like 232+, 241+, etc. that are not valid,
				// so we ignore them here.
				if (sdl_event.jbutton.button >= (int)JoyButton::MAX) {
					continue;
				}

				event.type = Event::BUTTON;
				event.index = sdl_event.jbutton.button; // Godot button constants are intentionally the same as SDL's, so we can just straight up use them
				event.pressed = sdl_event.jbutton.down;
				break;

			case SDL_EVENT_JOYSTICK_HAT_MOTION:
				SKIP_EVENT_FOR_GAMEPAD;

				event.type = Event::HAT;
				event.index = sdl_event.jhat.value; // Godot hat masks are identical to SDL hat masks, so we can just use them as-is.
				break;

			case SDL_EVENT_GAMEPAD_AXIS_MOTION:
				event.type = Event::AXIS;
				event.index = sdl_event.gaxis.axis; // Godot joy axis constants are already intentionally the same as SDL's
				if (sdl_event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || sdl_event.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
					// Gamepad triggers go from 0 to SDL_JOYSTICK_AXIS_MAX
					event.value = sdl_event.gaxis.value / (float)SDL_JOYSTICK_AXIS_MAX;
				} else {
					// Other axis go from SDL_JOYSTICK_AXIS_MIN to SDL_JOYSTICK_AXIS_MAX
					event.value =
							((sdl_event.gaxis.value - SDL_JOYSTICK_AXIS_MIN) / (float)(SDL_JOYSTICK_AXIS_MAX - SDL_JOYSTICK_AXIS_MIN) - 0.5f) * 2.0f;
				}
				break;

			// Do note SDL gamepads do not have separate events for the dpad
			case SDL_EVENT_GAMEPAD_BUTTON_UP:
			case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
				event.type = Event::BUTTON;
				event.index = sdl_event.gbutton.button; // Godot button constants are intentionally the same as SDL's, so we can just straight up use them
				event.pressed = sdl_event.gbutton.down;
				break;

			case SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN:
			case SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION:
			case SDL_EVENT_GAMEPAD_TOUCHPAD_UP:
				event.type = Event::TOUCHPAD;
				event.index = sdl_event.gtouchpad.touchpad;
				event.finger = sdl_event.gtouchpad.finger;
				event.position = Vector2(sdl_event.gtouchpad.x, sdl_event.gtouchpad.y);
				event.value = sdl_event.gtouchpad.pressure;
				event.pressed = sdl_event.type != SDL_EVENT_GAMEPAD_TOUCHPAD_UP;
				break;

			default:
				continue;
		}
		sdl_events.push_back(event);
	}

	for (SDL_JoystickID sdl_id : motion_sensors_enabled) {
		SDL_Gamepad *gamepad = SDL_GetGamepadFromID(sdl_id);
		float accel_data[3];
		float gyro_data[3];
		SDL_GetGamepadSensorData(gamepad, SDL_SENSOR_ACCEL, accel_data, 3);
		SDL_GetGamepadSensorData(gamepad, SDL_SENSOR_GYRO, gyro_data, 3);

		Motion sample;
		sample.sdl_id = sdl_id;
		sample.accel = Vector3(-accel_data[0], -accel_data[1], -accel_data[2]);
		sample.gyro = Vector3(gyro_data[0], gyro_data[1], gyro_data[2]);
		sdl_motion.push_back(sample);
	}

	if (sdl_events.is_empty() && sdl_motion.is_empty()) {
		return;
	}

	MutexLock lock(mutex);
	for (const Event &event : sdl_events) {
		// While the main thread is stalled, keep only the latest value of an axis that is still
		// waiting, as SDL itself does between updates. Other events keep their order.
		if (event.type == Event::AXIS && !events.is_empty()) {
			Event &last = events[events.size() - 1];
			if (last.type == Event::AXIS && last.sdl_id == event.sdl_id && last.index == event.index) {
				last.value = event.value;
				continue;
			}
		}
		events.push_back(event);
	}
	for (Attached &device : sdl_attached) {
		attached.push_back(std::move(device));
	}
	for (const Motion &sample : sdl_motion) {
		bool replaced = false;
		for (Motion &waiting : motion) {
			if (waiting.sdl_id == sample.sdl_id) {
				waiting = sample;
				replaced = true;
				break;
			}
		}
		if (!replaced) {
			motion.push_back(sample);
		}
	}
	sdl_events.clear();
	sdl_attached.clear();
	sdl_motion.clear();
}

void JoypadSDL::_sdl_attach(SDL_JoystickID p_sdl_id) {
	SDL_Joystick *joy = nullptr;
	SDL_Gamepad *gamepad = nullptr;
	Attached device;
	device.sdl_id = p_sdl_id;

	// Gamepads must be opened with SDL_OpenGamepad to get their special remapped events
	if (SDL_IsGamepad(p_sdl_id)) {
		gamepad = SDL_OpenGamepad(p_sdl_id);

		ERR_FAIL_NULL_MSG(gamepad,
				vformat("Error opening gamepad at index %d: %s", p_sdl_id, SDL_GetError()));

		device.name = SDL_GetGamepadName(gamepad);
		joy = SDL_GetGamepadJoystick(gamepad);

		print_verbose(vformat("SDL: Gamepad %s connected", SDL_GetGamepadName(gamepad)));
	} else {
		joy = SDL_OpenJoystick(p_sdl_id);
		ERR_FAIL_NULL_MSG(joy,
				vformat("Error opening joystick at index %d: %s", p_sdl_id, SDL_GetError()));

		device.name = SDL_GetJoystickName(joy);

		print_verbose(vformat("SDL: Joystick %s connected", SDL_GetJoystickName(joy)));
	}

	const int MAX_GUID_SIZE = 64;
	char guid[MAX_GUID_SIZE] = {};
	SDL_GUID joy_guid = SDL_GetJoystickGUID(joy);
	SDL_GUIDToString(joy_guid, guid, MAX_GUID_SIZE);
	SDL_PropertiesID propertiesID = SDL_GetJoystickProperties(joy);

	device.supports_force_feedback = SDL_GetBooleanProperty(propertiesID, SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false);
	device.guid = StringName(String(guid));
	device.supports_motion_sensors = SDL_GamepadHasSensor(gamepad, SDL_SENSOR_ACCEL) || SDL_GamepadHasSensor(gamepad, SDL_SENSOR_GYRO);
	device.has_light = SDL_GetBooleanProperty(propertiesID, SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN, false) || SDL_GetBooleanProperty(propertiesID, SDL_PROP_JOYSTICK_CAP_MONO_LED_BOOLEAN, false);
	device.num_touchpads = SDL_GetNumGamepadTouchpads(gamepad);

	Dictionary &joypad_info = device.info;
	// Skip Godot's mapping system if SDL already handles the joypad's mapping.
	joypad_info["mapping_handled"] = SDL_IsGamepad(p_sdl_id);
	joypad_info["raw_name"] = String::utf8(SDL_GetJoystickName(joy));
	joypad_info["vendor_id"] = itos(SDL_GetJoystickVendor(joy));
	joypad_info["product_id"] = itos(SDL_GetJoystickProduct(joy));

	const String serial = String(SDL_GetJoystickSerial(joy));
	if (!serial.is_empty()) {
		joypad_info["serial_number"] = serial;
	}

#if defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED) || defined(MACOS_ENABLED)
	const uint64_t steam_handle = SDL_GetGamepadSteamHandle(gamepad);
	if (steam_handle != 0) {
		joypad_info["steam_input_index"] = itos(steam_handle);
	}
#endif

#ifdef WINDOWS_ENABLED
	const int player_index = SDL_GetJoystickPlayerIndex(joy);
	if (player_index >= 0 && joy_guid.data[14] == 'x') { // See also "SDL_IsJoystickXInput" in "thirdparty/sdl/joystick/SDL_joystick.c".
		// For XInput controllers SDL_GetJoystickPlayerIndex returns the XInput user index.
		joypad_info["xinput_index"] = itos(player_index);
	}
#endif

	if (device.supports_motion_sensors) {
		// Data rate for all sensors should be the same.
		device.motion_sensors_rate = SDL_GetGamepadSensorDataRate(gamepad, SDL_SENSOR_ACCEL);
	}
	opened.push_back(p_sdl_id);

	Event event;
	event.type = Event::ATTACHED;
	event.sdl_id = p_sdl_id;
	sdl_events.push_back(event);
	sdl_attached.push_back(std::move(device));
}

void JoypadSDL::_sdl_close(SDL_JoystickID p_sdl_id) {
	if (!opened.erase(p_sdl_id)) {
		return;
	}
	motion_sensors_enabled.erase(p_sdl_id);

	if (SDL_IsGamepad(p_sdl_id)) {
		SDL_Gamepad *gamepad = SDL_GetGamepadFromID(p_sdl_id);
		SDL_CloseGamepad(gamepad);
	} else {
		SDL_Joystick *joy = SDL_GetJoystickFromID(p_sdl_id);
		SDL_CloseJoystick(joy);
	}
}

void JoypadSDL::_sdl_set_motion_sensors_enabled(SDL_JoystickID p_sdl_id, bool p_enable) {
	SDL_Gamepad *gamepad = SDL_GetGamepadFromID(p_sdl_id);
	SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_ACCEL, p_enable);
	SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_GYRO, p_enable);

	motion_sensors_enabled.erase(p_sdl_id);
	if (p_enable && opened.has(p_sdl_id)) {
		motion_sensors_enabled.push_back(p_sdl_id);
	}
}

void JoypadSDL::_sdl_quit() {
	while (!opened.is_empty()) {
		_sdl_close(opened[opened.size() - 1]);
	}
	SDL_Quit();
}

bool JoypadSDL::Joypad::has_joy_light() const {
	return has_light;
}

void JoypadSDL::Joypad::set_joy_light(const Color &p_color) {
#ifdef WINDOWS_ENABLED
	Request request;
	request.type = Request::LIGHT;
	request.sdl_id = sdl_instance_idx;
	request.color = p_color;
	owner->_push_request(request);
#else
	SDL_SetJoystickLED(SDL_GetJoystickFromID(sdl_instance_idx), p_color.get_r8(), p_color.get_g8(), p_color.get_b8());
#endif
}

bool JoypadSDL::Joypad::has_joy_motion_sensors() const {
	return supports_motion_sensors;
}

void JoypadSDL::Joypad::set_joy_motion_sensors_enabled(bool p_enable) {
#ifdef WINDOWS_ENABLED
	Request request;
	request.type = Request::MOTION_SENSORS;
	request.sdl_id = sdl_instance_idx;
	request.enable = p_enable;
	owner->_push_request(request);
#else
	owner->_sdl_set_motion_sensors_enabled(sdl_instance_idx, p_enable);
#endif
}

bool JoypadSDL::Joypad::has_joy_vibration() const {
	return supports_force_feedback;
}

int JoypadSDL::Joypad::get_joy_num_touchpads() const {
	return num_touchpads;
}

#endif // SDL_ENABLED
