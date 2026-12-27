// SPDX-FileCopyrightText: 2026 Max Chernyak
//
// SPDX-License-Identifier: GPL-2.0-or-later

#include "FlipPad.h"

#include "Flip/Flip.h"
#include "Logging/Logging.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

using namespace GemRB;
using Flip::Button;

// We read the raw joystick. SDL's gamepad layer would need a mapping for the
// Flip, and spruceOS can put a different one in the environment.
static constexpr char padName[] = "MIYOO Player1";

// In the order the Flip numbers them. Count stands for Menu, which is spruce's.
static constexpr std::array<Button, 11> buttons { { Button::B, Button::A, Button::Y, Button::X,
						    Button::L1, Button::R1, Button::Select, Button::Start,
						    Button::Count, Button::L3, Button::R3 } };

enum Axis { LeftX,
	    LeftY,
	    L2,
	    RightX,
	    RightY,
	    R2,
	    AxisCount };

struct HatDirection {
	uint8_t bit;
	Button button;
};

static constexpr HatDirection directions[] = {
	{ SDL_HAT_UP, Button::Up },
	{ SDL_HAT_RIGHT, Button::Right },
	{ SDL_HAT_DOWN, Button::Down },
	{ SDL_HAT_LEFT, Button::Left }
};

// Of a full push. The sticks don't settle exactly in the center.
static constexpr float deadZone = 0.22F;

static SDL_Joystick* pad = nullptr;
static uint8_t hat = SDL_HAT_CENTERED;
static float axes[AxisCount] = { 0, 0, -1, 0, 0, -1 }; // triggers rest at -1

static bool IsFlipPad(int device)
{
	const char* name = SDL_JoystickNameForIndex(device);
	if (name && std::strcmp(name, padName) == 0) return true;

	// Some versions of SDL call it by its USB identity, an Xbox 360 gamepad.
	return SDL_JoystickGetDeviceVendor(device) == 0x045e && SDL_JoystickGetDeviceProduct(device) == 0x028e;
}

void FlipPad::Open()
{
	for (int i = 0; i < SDL_NumJoysticks(); ++i) {
		if (!IsFlipPad(i)) continue;

		pad = SDL_JoystickOpen(i);
		if (pad) {
			Log(MESSAGE, "Flip", "Using gamepad \"{}\".", SDL_JoystickName(pad));
			return;
		}
	}
	Log(WARNING, "Flip", "Couldn't find gamepad \"{}\".", padName);
}

static void SendStick(Flip::Stick stick, float x, float y)
{
	float push = std::hypot(x, y);
	if (push < deadZone) {
		Flip::SetStick(stick, 0, 0);
		return;
	}
	// Start from zero at the edge of the dead zone, and stop at a full push.
	float scale = std::min((push - deadZone) / (1 - deadZone), 1.0F) / push;
	Flip::SetStick(stick, x * scale, y * scale);
}

static void MoveAxis(int axis, float value)
{
	if (axis >= AxisCount) return;

	float before = axes[axis];
	axes[axis] = value;

	switch (axis) {
		case L2:
		case R2:
			if ((before > 0) != (value > 0)) {
				Flip::SetButton(axis == L2 ? Button::L2 : Button::R2, value > 0);
			}
			break;
		case LeftX:
		case LeftY:
			SendStick(Flip::Stick::Left, axes[LeftX], axes[LeftY]);
			break;
		default:
			SendStick(Flip::Stick::Right, axes[RightX], axes[RightY]);
			break;
	}
}

static void MoveHat(uint8_t value)
{
	uint8_t changed = hat ^ value;
	hat = value;
	for (const auto& direction : directions) {
		if (changed & direction.bit) Flip::SetButton(direction.button, value & direction.bit);
	}
}

bool FlipPad::Handle(const SDL_Event& event)
{
	switch (event.type) {
		case SDL_JOYBUTTONDOWN:
		case SDL_JOYBUTTONUP:
			if (event.jbutton.button < buttons.size() && buttons[event.jbutton.button] != Button::Count) {
				Flip::SetButton(buttons[event.jbutton.button], event.type == SDL_JOYBUTTONDOWN);
			}
			return true;
		case SDL_JOYHATMOTION:
			MoveHat(event.jhat.value);
			return true;
		case SDL_JOYAXISMOTION:
			MoveAxis(event.jaxis.axis, std::max(event.jaxis.value / 32767.0F, -1.0F));
			return true;
		default:
			return false;
	}
}
