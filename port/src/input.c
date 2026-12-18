#include <string.h>
#include <ctype.h>
#include <math.h>
#include <SDL.h>
#include <PR/ultratypes.h>
#include <PR/os_thread.h>
#include <PR/os_cont.h>
#include "platform.h"
#include "net/net.h"
#include "game/modoptions.h"
#include "input.h"
#include "video.h"
#include "config.h"
#include "utils.h"
#include "system.h"
#include "fs.h"

#if !SDL_VERSION_ATLEAST(2, 0, 14)
// this was added in 2.0.14
#define SDL_CONTROLLER_TYPE_VIRTUAL SDL_CONTROLLER_TYPE_UNKNOWN
#endif

#define CONTROLLERDB_FNAME "gamecontrollerdb.txt"

#define MAX_BIND_STR 256

#define TRIG_THRESHOLD (30 * 256)
#define DEFAULT_DEADZONE 4096
#define DEFAULT_DEADZONE_RY 6144

#define WHEEL_UP_MASK SDL_BUTTON(VK_MOUSE_WHEEL_UP - VK_MOUSE_BEGIN + 1)
#define WHEEL_DN_MASK SDL_BUTTON(VK_MOUSE_WHEEL_DN - VK_MOUSE_BEGIN + 1)

#define CURSOR_HIDE_THRESHOLD 1
#define CURSOR_HIDE_TIME 3000000 // us

static SDL_GameController *pads[INPUT_MAX_CONTROLLERS];

#define CONTROLLERCFG_DEFAULT { \
	.rumbleOn = 0, \
	.rumbleScale = 0.5f, \
	.axisMap = { \
		{ SDL_CONTROLLER_AXIS_LEFTX,  SDL_CONTROLLER_AXIS_LEFTY  }, \
		{ SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY }, \
	}, \
	.sens = { 1.f, 1.f, 1.f, 1.f }, \
	.deadzone = { DEFAULT_DEADZONE, DEFAULT_DEADZONE, DEFAULT_DEADZONE, DEFAULT_DEADZONE_RY }, \
	.stickCButtons = 0, \
	.swapSticks = 1, \
	.deviceIndex = -1, \
	.cancelCButtons = 0, \
}

static struct controllercfg {
	s32 rumbleOn;
	f32 rumbleScale;
	u32 axisMap[2][2];
	f32 sens[4];
	s32 deadzone[4];
	s32 stickCButtons;
	s32 swapSticks;
	s32 deviceIndex;
	s32 cancelCButtons;
	s32 invertR[2];   // Invert Right Stick X/Y: the physical right stick's axes, as a negative RStickScaleX/Y
} padsCfg[INPUT_MAX_CONTROLLERS] = {
	CONTROLLERCFG_DEFAULT,
	CONTROLLERCFG_DEFAULT,
	CONTROLLERCFG_DEFAULT,
	CONTROLLERCFG_DEFAULT
};

static u32 binds[MAXCONTROLLERS][CK_TOTAL_COUNT][INPUT_MAX_BINDS];

// A bind flagged hold does not press its contkey bit straight away: the bit
// arrives only once the key has been held INPUT_BIND_HOLD_MS, and a tap bind
// sharing the same key pulses on release instead (see inputBindPressedPad).
// Written into pd.ini as a "/HOLD" suffix on the key's name, so the flag
// survives the bind string round-trip.
static s32 bindHold[MAXCONTROLLERS][CK_TOTAL_COUNT][INPUT_MAX_BINDS];
// Per-slot hold state, counted in ms in inputUpdate(): 0 idle, the ms held so
// far while held, CROSSED (the hold bit is live), PULSE a tap pulse latched
// on an early release and kept until a pad read consumes it. The count is in
// milliseconds, not update frames: inputUpdate runs once a rendered frame,
// but online the pad is sampled once per 60Hz net tick (netTickReadPad) -
// counting frames made the threshold shorter the higher the framerate ran,
// so a tap that reloaded in the 60fps combat simulator crossed the hold and
// opened the wheel in the faster-running lobby. And a pulse that lasted one
// update could start and end between two tick reads: latch it, and let the
// reader (inputConsumeHoldPulses) be the one to clear it.
static s32 bindHoldTime[MAXCONTROLLERS][CK_TOTAL_COUNT][INPUT_MAX_BINDS];
// 250ms is the 15 frames the count ran at when everything was 60fps
#define INPUT_BIND_HOLD_MS 250
#define INPUT_BIND_HOLD_CROSSED 0x7FF0
#define INPUT_BIND_HOLD_PULSE 0x7FF1
// pd.ini's text for each bind: what configLoad() read until inputInit() has
// parsed it, and what inputSaveBinds() makes of binds[] after that
static char bindStrs[MAXCONTROLLERS][CK_TOTAL_COUNT][MAX_BIND_STR];
static s32 bindsLoaded = 0;

static s32 fakeControllers = 0;
static s32 firstController = 0;
static s32 connectedMask = 0;

static s32 numJoysticks = 0;

static s32 useHIDAPI = 1;
static s32 useRawInput = 0;
// What inputInit() gave SDL. Its hints are read when the controller subsystem
// starts, so a change from the menu waits for the next start.
static s32 useHIDAPIActive = 1;
static s32 useRawInputActive = 0;

static s32 mouseEnabled = 1;
static s32 mouseX, mouseY;
static s32 mouseDX, mouseDY;
static u32 mouseButtons;
static s32 mouseWheel = 0;

static s32 mouseLocked = 0;
static s32 mouseLockMode = MLOCK_AUTO;
static u64 mouseCursorTime = 0;
static s32 mouseShowCursor = 1;
// frames left of a screen's request to hide the pointer (inputMouseHideCursorThisFrame())
static s32 mouseHideFrames = 0;
// what SDL was last told
static s32 mouseCursorShown = 1;

static f32 mouseSensX = 2.5f;
static f32 mouseSensY = 2.5f;

static s32 lastKey = 0;
static s32 textInput = 0;

// the last press was a key or a mouse button (1) or a controller's (0)
static s32 lastPressKeyboard = 1;

// keys held when text input stopped: up until let go (inputStopTextInput)
static u8 keyLatched[VK_MOUSE_BEGIN - VK_KEYBOARD_BEGIN];

// Typed characters not yet read, oldest first. One character used to be kept
// per frame and the rest of that frame's thrown away, so a quick typist, or a
// slow frame (a 4K screen, wine), lost letters: "kb note" arrived as "k noe".
#define TEXT_QUEUE_SIZE 64
static char textQueue[TEXT_QUEUE_SIZE];
static s32 textQueueHead = 0;
static s32 textQueueLen = 0;

static char *clipboardText = NULL;

static const char *ckNames[CK_TOTAL_COUNT] = {
	"R_CBUTTONS",
	"L_CBUTTONS",
	"D_CBUTTONS",
	"U_CBUTTONS",
	"R_TRIG",
	"L_TRIG",
	"X_BUTTON",
	"Y_BUTTON",
	"R_JPAD",
	"L_JPAD",
	"D_JPAD",
	"U_JPAD",
	"START_BUTTON",
	"Z_TRIG",
	"B_BUTTON",
	"A_BUTTON",
	"STICK_XNEG",
	"STICK_XPOS",
	"STICK_YNEG",
	"STICK_YPOS",
	"ACCEPT_BUTTON",
	"CANCEL_BUTTON",
	"CK_0040",
	"CK_0080",
	"CK_0100",
	"CK_0200",
	"CK_0400",
	"CK_0800", // the combat roll's slot: nothing reads it since the dodge came onto the crouch button's double tap, but every config written since it existed has a line for it
	"CK_1000",
	"CK_2000",
	"CK_4000",
	"CK_8000"
};

static const char *vkPunctNames[] = {
	"MINUS", "EQUALS", "LEFTBRACKET", "RIGHTBRACKET", "BACKSLASH",
	"HASH", "SEMICOLON", "APOSTROPHE", "GRAVE", "COMMA", "PERIOD", "SLASH"
};

static const char *vkMouseNames[] = {
	"MOUSE_LEFT",
	"MOUSE_MIDDLE",
	"MOUSE_RIGHT",
	"MOUSE_X1",
	"MOUSE_X2",
	"MOUSE_WHEEL_UP",
	"MOUSE_WHEEL_DN",
};

static const char *vkJoyNames[] = {
	"JOY1_A",
	"JOY1_B",
	"JOY1_X",
	"JOY1_Y",
	"JOY1_BACK",
	"JOY1_GUIDE",
	"JOY1_START",
	"JOY1_LSTICK",
	"JOY1_RSTICK",
	"JOY1_LSHOULDER",
	"JOY1_RSHOULDER",
	"JOY1_DPAD_UP",
	"JOY1_DPAD_DOWN",
	"JOY1_DPAD_LEFT",
	"JOY1_DPAD_RIGHT",
	"JOY1_BUTTON_15",
	"JOY1_BUTTON_16",
	"JOY1_BUTTON_17",
	"JOY1_BUTTON_18",
	"JOY1_BUTTON_19",
	"JOY1_TOUCHPAD",
	"JOY1_BUTTON_21",
	"JOY1_BUTTON_22",
	"JOY1_BUTTON_23",
	"JOY1_BUTTON_24",
	"JOY1_BUTTON_25",
	"JOY1_BUTTON_26",
	"JOY1_BUTTON_27",
	"JOY1_BUTTON_28",
	"JOY1_BUTTON_29",
	"JOY1_LTRIGGER",
	"JOY1_RTRIGGER",
};

static char vkNames[VK_TOTAL_COUNT][64];

static s8 vkPrevState[VK_TOTAL_COUNT];

// the keyboard and mouse as inputUpdate() saw them this frame and the last,
// for inputKeyPressedThisFrame()
static s8 vkFrameState[VK_JOY_BEGIN];
static s8 vkLastFrameState[VK_JOY_BEGIN];

// The per-controller halves of the two layout templates below, shared with
// the defaults: a fresh install (and a reset to PC defaults) gets the layout
// the options call for, instead of the templates being re-applied over the
// player's binds at every startup.
static void inputApplyAkimboTriggersCtrl(s32 ctrl, s32 on);
static void inputApplyMeleeButtonCtrl(s32 ctrl, s32 on);

void inputSetDefaultKeyBinds(s32 cidx, s32 n64mode)
{
	// TODO: make VK constants for all these
	static const u32 pckbbinds[][3] = {
		{ CK_B,             SDL_SCANCODE_E,      0                   },
		{ CK_X,             SDL_SCANCODE_R,      0                   },
		// Fire Left / Aim: the Aim Mode row's button (PD Default's manual
		// aim or ADS Mode's sight raise with an empty left hand). It took
		// the R trigger's old PD-Aim keys when the two aim buttons merged.
		{ CK_0040,          VK_MOUSE_RIGHT,      SDL_SCANCODE_Z      },
		{ CK_LTRIG,         SDL_SCANCODE_F,      SDL_SCANCODE_X      },
		{ CK_ZTRIG,         VK_MOUSE_LEFT,       SDL_SCANCODE_SPACE  },
		{ CK_START,         SDL_SCANCODE_TAB,    0                   },
		{ CK_DPAD_D,        SDL_SCANCODE_Q,      VK_MOUSE_MIDDLE     },
		{ CK_DPAD_U,        0,                   0                   },
		{ CK_Y,             VK_MOUSE_WHEEL_DN,   0                   },
		{ CK_DPAD_L,        VK_MOUSE_WHEEL_UP,   0                   },
		{ CK_C_D,           SDL_SCANCODE_S,      0                   },
		{ CK_C_U,           SDL_SCANCODE_W,      0                   },
		{ CK_C_R,           SDL_SCANCODE_D,      0                   },
		{ CK_C_L,           SDL_SCANCODE_A,      0                   },
		{ CK_STICK_XNEG,    SDL_SCANCODE_LEFT,   0                   },
		{ CK_STICK_XPOS,    SDL_SCANCODE_RIGHT,  0                   },
		{ CK_STICK_YNEG,    SDL_SCANCODE_DOWN,   0                   },
		{ CK_STICK_YPOS,    SDL_SCANCODE_UP,     0                   },
		// Sprint took LShift, so half crouch moved to the key the combat roll
		// vacated - which is free in the code, since nothing has read the roll's
		// slot since the dodge came onto the crouch button's second tap.
		{ CK_4000,          SDL_SCANCODE_C,      0                   },
		{ CK_2000,          SDL_SCANCODE_LCTRL,  0                   },
		{ CK_0100,          SDL_SCANCODE_LSHIFT, 0                   },
		{ CK_0400,          0,                   0                   },
		// The melee button: R. The row above has always carried R in the
		// table, but nothing in the game has ever read that slot, so the key
		// is free for a command of its own; the bind list can show it because
		// that row's name is hidden.
		{ CK_0200,          SDL_SCANCODE_R,      SDL_SCANCODE_R      },
		{ CK_1000,          SDL_SCANCODE_V,      0                   },
		{ CK_ACCEPT,        SDL_SCANCODE_RETURN, SDL_SCANCODE_E      },
		{ CK_CANCEL,        VK_MOUSE_RIGHT,      0                   },
	};

	static const u32 pcjoybinds[][2] = {
		{ CK_A,      SDL_CONTROLLER_BUTTON_A             },
		{ CK_X,      SDL_CONTROLLER_BUTTON_X             },
		{ CK_Y,      SDL_CONTROLLER_BUTTON_Y             },
		// D-pad right also cycles forward: a tap of it (the hand menu's
		// hold bind on the same button defers the tap to its release).
		{ CK_Y,      SDL_CONTROLLER_BUTTON_DPAD_RIGHT    },
		// (its pad B went to crouch; D-pad left, via L_CBUTTONS, is the pad's
		// weapon back now)
		{ CK_DPAD_L, SDL_CONTROLLER_BUTTON_DPAD_LEFT,    },
		{ CK_DPAD_D, SDL_CONTROLLER_BUTTON_LEFTSHOULDER  },
		// RB is fire mode (the right hand's alt button) and stays there:
		// the melee button is on B, below.
		{ CK_LTRIG,  SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
		// Fire Left / Aim took LT, the PD-Aim key it replaced (2026-12-17).
		{ CK_0040,  VK_JOY1_LTRIG - VK_JOY1_BEGIN       },
		{ CK_ZTRIG,  VK_JOY1_RTRIG - VK_JOY1_BEGIN       },
		{ CK_START,  SDL_CONTROLLER_BUTTON_START         },
		{ CK_C_D,    SDL_CONTROLLER_BUTTON_DPAD_DOWN     },
		{ CK_C_U,    SDL_CONTROLLER_BUTTON_DPAD_UP       },
		{ CK_C_R,    SDL_CONTROLLER_BUTTON_DPAD_RIGHT    },
		{ CK_C_L,    SDL_CONTROLLER_BUTTON_DPAD_LEFT     },
		{ CK_ACCEPT, SDL_CONTROLLER_BUTTON_A             },
		{ CK_CANCEL, SDL_CONTROLLER_BUTTON_B             },
		// Crouch, and with it the dodge, came off the left stick click onto
		// B, and in 2026-12-16 onto the right stick click, B becoming the
		// melee button's. B's other job is menu Cancel, and the two live in
		// different places: B cancels in a menu and punches in a level.
		// Weapon back keeps D-pad left, which every config has had it on
		// since.
		{ CK_8000,   SDL_CONTROLLER_BUTTON_RIGHTSTICK    },
		{ CK_0200,   SDL_CONTROLLER_BUTTON_B             },
		{ CK_0100,   SDL_CONTROLLER_BUTTON_LEFTSTICK     },
		// The right stick click carried nothing by default until crouch
		// moved onto it above.
		{ CK_1000,   SDL_CONTROLLER_BUTTON_BACK          },
	};

	static const u32 n64kbbinds[][3] = {
		{ CK_A,          SDL_SCANCODE_Q,      0                  },
		{ CK_B,          SDL_SCANCODE_E,      0                  },
		{ CK_RTRIG,      VK_MOUSE_RIGHT,      SDL_SCANCODE_LALT  },
		{ CK_LTRIG,      SDL_SCANCODE_F,      0                  },
		{ CK_ZTRIG,      VK_MOUSE_LEFT,       SDL_SCANCODE_SPACE },
		{ CK_START,      SDL_SCANCODE_RETURN, 0                  },
		{ CK_C_D,        SDL_SCANCODE_S,      0                  },
		{ CK_C_U,        SDL_SCANCODE_W,      0                  },
		{ CK_C_R,        SDL_SCANCODE_D,      0                  },
		{ CK_C_L,        SDL_SCANCODE_A,      0                  },
		{ CK_DPAD_L,     SDL_SCANCODE_LEFT,   0                  },
		{ CK_DPAD_R,     SDL_SCANCODE_RIGHT,  0                  },
		{ CK_DPAD_D,     SDL_SCANCODE_DOWN,   0                  },
		{ CK_DPAD_U,     SDL_SCANCODE_UP,     0                  },
		{ CK_STICK_YNEG, SDL_SCANCODE_K,      0                  },
		{ CK_STICK_YPOS, SDL_SCANCODE_I,      0                  },
		{ CK_STICK_XNEG, SDL_SCANCODE_J,      0                  },
		{ CK_STICK_XPOS, SDL_SCANCODE_L,      0                  },
	};

	static const u32 n64joybinds[][2] = {
		{ CK_A,      SDL_CONTROLLER_BUTTON_A             },
		{ CK_B,      SDL_CONTROLLER_BUTTON_B             },
		{ CK_LTRIG,  SDL_CONTROLLER_BUTTON_LEFTSHOULDER  },
		{ CK_RTRIG,  SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
		{ CK_ZTRIG,  VK_JOY1_RTRIG - VK_JOY1_BEGIN       },
		{ CK_START,  SDL_CONTROLLER_BUTTON_START         },
		{ CK_DPAD_D, SDL_CONTROLLER_BUTTON_DPAD_DOWN     },
		{ CK_DPAD_U, SDL_CONTROLLER_BUTTON_DPAD_UP       },
		{ CK_DPAD_L, SDL_CONTROLLER_BUTTON_DPAD_LEFT     },
		{ CK_DPAD_R, SDL_CONTROLLER_BUTTON_DPAD_RIGHT    },
	};

	memset(binds[cidx], 0, sizeof(binds[cidx]));
	memset(bindHold[cidx], 0, sizeof(bindHold[cidx]));
	memset(bindHoldTime[cidx], 0, sizeof(bindHoldTime[cidx]));

	const u32 (*kbbinds)[3];
	const u32 (*joybinds)[2];
	u32 numkbbinds;
	u32 numjoybinds;
	if (n64mode) {
		kbbinds = n64kbbinds;
		joybinds = n64joybinds;
		numkbbinds = sizeof(n64kbbinds) / sizeof(n64kbbinds[0]);
		numjoybinds = sizeof(n64joybinds) / sizeof(n64joybinds[0]);
	} else {
		kbbinds = pckbbinds;
		joybinds = pcjoybinds;
		numkbbinds = sizeof(pckbbinds) / sizeof(pckbbinds[0]);
		numjoybinds = sizeof(pcjoybinds) / sizeof(pcjoybinds[0]);
	}

	if (cidx == 0) {
		for (u32 i = 0; i < numkbbinds; ++i) {
			for (s32 j = 1; j < 3; ++j) {
				if (kbbinds[i][j]) {
					inputKeyBind(cidx, kbbinds[i][0], j - 1, kbbinds[i][j]);
				}
			}
		}
	}

	for (u32 i = 0; i < numjoybinds; ++i) {
		inputKeyBind(cidx, joybinds[i][0], -1, VK_JOY_BEGIN + cidx * INPUT_MAX_CONTROLLER_BUTTONS + joybinds[i][1]);
	}

	// The PC layout the options ask for, baked into the defaults where a
	// player who never touches them still gets it: Akimbo Triggers first,
	// then the melee button, which owns RB while the triggers are on (the
	// order startup used to apply them in). The N64 defaults stay stock.
	if (!n64mode) {
		if (g_ModOptions.akimbotriggers) {
			inputApplyAkimboTriggersCtrl(cidx, 1);
		}
		if (g_ModOptions.meleebutton) {
			inputApplyMeleeButtonCtrl(cidx, 1);
		}
	}
}

static inline s32 inputDeviceIndexFromId(const SDL_JoystickID id) {
	for (s32 jidx = 0; jidx < numJoysticks; ++jidx) {
		if (SDL_JoystickGetDeviceInstanceID(jidx) == id) {
			return jidx;
		}
	}
	return -1;
}

static inline SDL_JoystickID inputControllerGetId(SDL_GameController *ctrl)
{
	return SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(ctrl));
}

static inline void inputInitController(const s32 cidx, const s32 jidx)
{
#if SDL_VERSION_ATLEAST(2, 0, 18)
	// SDL_GameControllerHasRumble() appeared in 2.0.18 even though SDL_GameControllerRumble() is in 2.0.9
	padsCfg[cidx].rumbleOn = SDL_GameControllerHasRumble(pads[cidx]);
#else
	// assume that all joysticks with haptic feedback support will support rumble
	padsCfg[cidx].rumbleOn = SDL_JoystickIsHaptic(SDL_GameControllerGetJoystick(pads[cidx]));
	if (!padsCfg[cidx].rumbleOn) {
		// at least on Windows some controllers will report no haptics, but rumble will still function
		// just assume it's supported if the controller is of known type
		const SDL_GameControllerType ctype = SDL_GameControllerGetType(pads[cidx]);
		padsCfg[cidx].rumbleOn = ctype && (ctype != SDL_CONTROLLER_TYPE_VIRTUAL);
	}
#endif

	// make the LEDs on the controller indicate which player it's for
	SDL_GameControllerSetPlayerIndex(pads[cidx], cidx);

	// remember the joystick index
	padsCfg[cidx].deviceIndex = jidx;

	connectedMask |= (1 << cidx);

	sysLogPrintf(LOG_NOTE, "input: assigned controller '%d: (%s)' (id %d) to player %d",
		jidx, SDL_GameControllerName(pads[cidx]), inputControllerGetId(pads[cidx]), cidx);

	SDL_Joystick* joy = SDL_GameControllerGetJoystick(pads[cidx]);
	if (joy) {
		char guidStr[1024] = "";
		SDL_JoystickGUID guid = SDL_JoystickGetGUID(joy);
		SDL_JoystickGetGUIDString(guid, guidStr, sizeof(guidStr));
		sysLogPrintf(LOG_NOTE, "input: GUID for controller %d: %s", jidx, guidStr);
	}
}

static inline void inputCloseController(const s32 cidx)
{
	sysLogPrintf(LOG_NOTE, "input: removed controller '%d: (%s)' (id %d) from player %d",
		padsCfg[cidx].deviceIndex, SDL_GameControllerName(pads[cidx]), inputControllerGetId(pads[cidx]), cidx);

	// reset player LEDs
	SDL_GameControllerSetPlayerIndex(pads[cidx], -1);

	SDL_GameControllerClose(pads[cidx]);

	pads[cidx] = NULL;
	padsCfg[cidx].rumbleOn = 0;

	if (cidx) {
		connectedMask &= ~(1 << cidx);
	}
}

static inline s32 inputControllerGetIndex(SDL_GameController *ctrl)
{
	if (ctrl) {
		for (s32 i = 0; i < INPUT_MAX_CONTROLLERS; ++i) {
			if (pads[i] == ctrl) {
				return i;
			}
		}
	}
	return -1;
}

static inline s32 inputControllerGetIndexByDeviceIndex(const s32 jidx)
{
	for (s32 cidx = 0; cidx < INPUT_MAX_CONTROLLERS; ++cidx) {
		if (pads[cidx] && padsCfg[cidx].deviceIndex == jidx) {
			return cidx;
		}
	}
	return -1;
}

static inline s32 inputControllerGetIndexById(const SDL_JoystickID jid)
{
	for (s32 cidx = 0; cidx < INPUT_MAX_CONTROLLERS; ++cidx) {
		if (pads[cidx]) {
			if (inputControllerGetId(pads[cidx]) == jid) {
				return cidx;
			}
		}
	}
	return -1;
}

static inline void inputCloseAllControllers(void)
{
	for (s32 cidx = 0; cidx < INPUT_MAX_CONTROLLERS; ++cidx) {
		if (pads[cidx]) {
			inputCloseController(cidx);
			pads[cidx] = NULL;
		}
	}

	connectedMask = 1; // always report first controller as connected
}

static inline s32 inputTryController(const s32 cidx, const s32 jidx)
{
	if (!pads[cidx]) {
		pads[cidx] = SDL_GameControllerOpen(jidx);
		if (pads[cidx]) {
			inputInitController(cidx, jidx);
			return 1;
		}
	}
	return 0;
}

static inline void inputInitAllControllers(void)
{
	SDL_GameControllerUpdate();

	numJoysticks = SDL_NumJoysticks();

	connectedMask = 1; // always report first controller as connected

	// first try to assign the controllers that we had last time
	// we're still free to check by device index before any controller device events fire
	for (s32 cidx = 0; cidx < INPUT_MAX_CONTROLLERS; ++cidx) {
		const s32 jidx = padsCfg[cidx].deviceIndex;
		if (jidx >= 0 && jidx < numJoysticks) {
			if (SDL_IsGameController(jidx) && inputControllerGetIndexByDeviceIndex(jidx) < 0) {
				// using the full assign function in case user sets same index for several players
				if (inputTryController(cidx, jidx)) {
					// success
					continue;
				}
			}
			// nothing was there, forget it
			padsCfg[cidx].deviceIndex = -1;
		}
	}

	// now try autofilling the rest, starting with firstController
	for (s32 jidx = 0; jidx < numJoysticks; ++jidx) {
		if (SDL_IsGameController(jidx) && inputControllerGetIndexByDeviceIndex(jidx) < 0) {
			for (s32 cidx = firstController; cidx < INPUT_MAX_CONTROLLERS; ++cidx) {
				if (inputTryController(cidx, jidx)) {
					break;
				}
			}
		}
	}

	const s32 overrideMask = (1 << fakeControllers) - 1;
	if (overrideMask) {
		connectedMask = overrideMask;
	}
}

static int inputEventFilter(void *data, SDL_Event *event)
{
	switch (event->type) {
		case SDL_CONTROLLERDEVICEADDED:
			for (s32 i = firstController; i < INPUT_MAX_CONTROLLERS; ++i) {
				if (!pads[i]) {
					pads[i] = SDL_GameControllerOpen(event->cdevice.which);
					if (pads[i]) {
						inputInitController(i, event->cdevice.which);
					}
					break;
				}
			}
			break;

		case SDL_CONTROLLERDEVICEREMOVED: {
			SDL_GameController *ctrl = SDL_GameControllerFromInstanceID(event->cdevice.which);
			const s32 idx = inputControllerGetIndex(ctrl);
			if (idx >= 0) {
				inputCloseController(idx);
				padsCfg[idx].deviceIndex = -1;
			}
			break;
		}

		case SDL_JOYDEVICEADDED:
		case SDL_JOYDEVICEREMOVED:
			numJoysticks = SDL_NumJoysticks(); // joystick count has changed
			break;

		case SDL_MOUSEWHEEL:
			mouseWheel = event->wheel.y;
			if (!lastKey && mouseWheel) {
				lastKey = (mouseWheel < 0) + VK_MOUSE_WHEEL_UP;
			}
			break;

		case SDL_MOUSEBUTTONDOWN:
			lastPressKeyboard = 1;
			if (!lastKey) {
				lastKey = VK_MOUSE_BEGIN - 1 + event->button.button;
			}
			break;

		case SDL_KEYDOWN:
			lastPressKeyboard = 1;
			// A held Enter's repeats are not presses: the Enter that opened a
			// keyboard dialog would otherwise confirm it half a second later
			// (inputTextHandler). Backspace's repeats are wanted.
			if (!lastKey && !(event->key.repeat
					&& (event->key.keysym.scancode == SDL_SCANCODE_RETURN
						|| event->key.keysym.scancode == SDL_SCANCODE_KP_ENTER))) {
				lastKey = VK_KEYBOARD_BEGIN + event->key.keysym.scancode;
			}
			break;

		case SDL_CONTROLLERBUTTONDOWN:
			lastPressKeyboard = 0;
			if (!lastKey) {
				lastKey = VK_JOY1_BEGIN + event->cbutton.button;
				SDL_GameController *ctrl = SDL_GameControllerFromInstanceID(event->cdevice.which);
				const s32 idx = inputControllerGetIndex(ctrl);
				if (idx >= 0) {
					lastKey += idx * INPUT_MAX_CONTROLLER_BUTTONS;
				}
			}
			break;

		case SDL_CONTROLLERAXISMOTION:
			if (event->caxis.value > 0x4000 || event->caxis.value < -0x4000) {
				lastPressKeyboard = 0;
			}
			if (!lastKey) {
				if (event->caxis.axis >= SDL_CONTROLLER_AXIS_TRIGGERLEFT && event->caxis.value > TRIG_THRESHOLD) {
					lastKey = VK_JOY1_LTRIG + (event->caxis.axis - SDL_CONTROLLER_AXIS_TRIGGERLEFT);
					SDL_GameController *ctrl = SDL_GameControllerFromInstanceID(event->cdevice.which);
					const s32 idx = inputControllerGetIndex(ctrl);
					if (idx >= 0) {
						lastKey += idx * INPUT_MAX_CONTROLLER_BUTTONS;
					}
				}
			}
			break;

		case SDL_TEXTINPUT:
			for (const char *c = event->text.text; *c && textQueueLen < TEXT_QUEUE_SIZE; ++c) {
				if ((u8)*c < 0x80) {
					textQueue[(textQueueHead + textQueueLen++) % TEXT_QUEUE_SIZE] = *c;
				}
			}
			break;

		default:
			break;
	}

	return 0;
}

static inline void inputGetScancodeName(const SDL_Scancode sc, char *out, size_t len)
{
		const char *scname = SDL_GetScancodeName(sc);
		if (scname) {
			strncpy(out, scname, len - 1);
			for (u32 i = 0; i < len && out[i]; ++i) {
				if (out[i] == ' ') {
					out[i] = '_';
				} else {
					out[i] = toupper(out[i]);
				}
			}
		} else {
			snprintf(out, len, "KEY%d", (s32)sc);
		}
}

static inline void inputInitKeyNames(void)
{
	for (SDL_Scancode key = SDL_SCANCODE_A; key <= SDL_SCANCODE_SPACE; ++key) {
		inputGetScancodeName(key, vkNames[key], sizeof(vkNames[key]));
	}

	// special characters
	for (SDL_Scancode key = SDL_SCANCODE_MINUS; key < SDL_SCANCODE_CAPSLOCK; ++key) {
		strcpy(vkNames[key], vkPunctNames[key - SDL_SCANCODE_MINUS]);
	}

	for (SDL_Scancode key = SDL_SCANCODE_CAPSLOCK; key <= SDL_SCANCODE_NUMLOCKCLEAR; ++key) {
		inputGetScancodeName(key, vkNames[key], sizeof(vkNames[key]));
	}

	// keypad names
	strcpy(vkNames[SDL_SCANCODE_KP_DIVIDE], "KP_DIVIDE");
	strcpy(vkNames[SDL_SCANCODE_KP_MULTIPLY], "KP_MULTIPLY");
	strcpy(vkNames[SDL_SCANCODE_KP_MINUS], "KP_MINUS");
	strcpy(vkNames[SDL_SCANCODE_KP_PLUS], "KP_PLUS");
	strcpy(vkNames[SDL_SCANCODE_KP_ENTER], "KP_ENTER");
	strcpy(vkNames[SDL_SCANCODE_KP_PERIOD], "KP_PERIOD");
	strcpy(vkNames[SDL_SCANCODE_KP_EQUALS], "KP_EQUALS");
	for (SDL_Scancode key = SDL_SCANCODE_KP_1; key < SDL_SCANCODE_KP_0; ++key) {
		char tmp[8] = "KP_1";
		tmp[3] = '1' + (key - SDL_SCANCODE_KP_1);
		strcpy(vkNames[key], tmp);
	}

	for (SDL_Scancode key = SDL_SCANCODE_LCTRL; key <= SDL_SCANCODE_RGUI; ++key) {
		inputGetScancodeName(key, vkNames[key], sizeof(vkNames[key]));
	}

	// mouse names
	for (u32 vk = VK_MOUSE_BEGIN; vk < VK_JOY1_BEGIN; ++vk) {
		strcpy(vkNames[vk], vkMouseNames[vk - VK_MOUSE_BEGIN]);
	}

	// joystick names
	for (u32 vk = VK_JOY1_BEGIN; vk < VK_TOTAL_COUNT; ++vk) {
		const u32 jidx = (vk - VK_JOY1_BEGIN) / INPUT_MAX_CONTROLLER_BUTTONS;
		const u32 jbtn = (vk - VK_JOY1_BEGIN) % INPUT_MAX_CONTROLLER_BUTTONS;
		strcpy(vkNames[vk], vkJoyNames[jbtn]);
		vkNames[vk][3] = '1' + jidx;
	}
}

void inputSaveBinds(void)
{
	char *bindstr;

	// Before inputInit() binds[] is empty and bindStrs[] is still what pd.ini
	// said, which a save then has to write back as it is
	if (!bindsLoaded) {
		return;
	}

	for (s32 i = 0; i < MAXCONTROLLERS; ++i) {
		for (u32 ck = 0; ck < CK_TOTAL_COUNT; ++ck) {
			bindstr = bindStrs[i][ck];
			bindstr[0] = '\0';
			for (s32 b = 0; b < INPUT_MAX_BINDS; ++b) {
				if (binds[i][ck][b]) {
					if (bindstr[0]) {
						strncat(bindstr, ", ", MAX_BIND_STR - 1);
					}
					strncat(bindstr, inputGetKeyName(binds[i][ck][b]), MAX_BIND_STR - 1);
					if (bindHold[i][ck][b]) {
						strncat(bindstr, "/HOLD", MAX_BIND_STR - 1);
					}
				}
			}
			if (!bindstr[0]) {
				strcpy(bindstr, "NONE");
			}
		}
	}
}

static s32 inputKeyBindSlot(s32 idx, u32 ck, s32 bind, u32 vk)
{
	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS || bind >= INPUT_MAX_BINDS || ck >= CK_TOTAL_COUNT) {
		return -1;
	}

	if (bind < 0) {
		for (s32 i = 0; i < INPUT_MAX_BINDS; ++i) {
			if (binds[idx][ck][i] == 0) {
				bind = i;
				break;
			}
		}
		if (bind < 0) {
			bind = INPUT_MAX_BINDS - 1; // just overwrite last
		}
	}

	binds[idx][ck][bind] = vk;
	bindHold[idx][ck][bind] = 0;
	bindHoldTime[idx][ck][bind] = 0;
	return bind;
}

/**
 * The string is left as it is: strtok() cuts the one it is given at every
 * comma, and cut in place it was bindStrs[] - the text pd.ini is written from -
 * left holding only each bind's first key. Every save from the middle of a
 * session (patch notes seen, Enhancements On/Off, HD Assets, the report name)
 * then wrote that, and a game that did not get as far as cleanup() afterwards
 * started next time with player 1's pad down to A and the left stick click:
 * the keyboard key comes first in every line the pad shares with it (tester
 * F3s 20260929-165655, -165841, -165957: D-pad, B and Start gone, the stick
 * still working). inputMendCutPadBinds() puts a config left like that right.
 */
static inline void inputParseBindString(const s32 ctrl, const u32 ck, const char *src)
{
	char bindstr[MAX_BIND_STR];

	if (!src[0]) {
		// empty string, keep defaults
		return;
	}

	strncpy(bindstr, src, sizeof(bindstr) - 1);
	bindstr[sizeof(bindstr) - 1] = '\0';

	// unbind all first
	memset(binds[ctrl][ck], 0, sizeof(binds[ctrl][ck]));
	memset(bindHold[ctrl][ck], 0, sizeof(bindHold[ctrl][ck]));
	memset(bindHoldTime[ctrl][ck], 0, sizeof(bindHoldTime[ctrl][ck]));

	if (!strcasecmp(bindstr, "NONE")) {
		// explicitly nothing bound
		return;
	}

	const char *tok = strtok(bindstr, ", ");
	while (tok) {
		if (tok[0]) {
			char keyname[MAX_BIND_STR];
			const s32 len = (s32)strlen(tok);
			s32 hold = 0;

			strncpy(keyname, tok, sizeof(keyname) - 1);
			keyname[sizeof(keyname) - 1] = '\0';
			if (len > 5 && !strcasecmp(tok + len - 5, "/HOLD")) {
				keyname[len - 5] = '\0';
				hold = 1;
			}

			const s32 vk = inputGetKeyByName(keyname);
			if (vk > 0) {
				const s32 slot = inputKeyBindSlot(ctrl, ck, -1, vk);
				if (slot >= 0) {
					bindHold[ctrl][ck][slot] = hold;
				}
			}
		}
		tok = strtok(NULL, ", ");
	}
}

static s32 inputHasBind(s32 ctrl, u32 ck, u32 vk)
{
	s32 b;

	for (b = 0; b < INPUT_MAX_BINDS; ++b) {
		if (binds[ctrl][ck][b] == vk) {
			return 1;
		}
	}

	return 0;
}

static void inputRemoveBind(s32 ctrl, u32 ck, u32 vk)
{
	s32 b;

	for (b = 0; b < INPUT_MAX_BINDS; ++b) {
		if (binds[ctrl][ck][b] == vk) {
			binds[ctrl][ck][b] = 0;
			bindHold[ctrl][ck][b] = 0;
			bindHoldTime[ctrl][ck][b] = 0;
		}
	}
}

static void inputEnsureBind(s32 ctrl, u32 ck, u32 vk)
{
	if (!inputHasBind(ctrl, ck, vk)) {
		inputKeyBind(ctrl, ck, -1, vk);
	}
}

static void inputEnsureBindHold(s32 ctrl, u32 ck, u32 vk)
{
	for (s32 b = 0; b < INPUT_MAX_BINDS; ++b) {
		if (binds[ctrl][ck][b] == vk) {
			bindHold[ctrl][ck][b] = 1;
			return;
		}
	}

	s32 slot = inputKeyBindSlot(ctrl, ck, -1, vk);

	if (slot >= 0) {
		bindHold[ctrl][ck][slot] = 1;
	}
}

/**
 * Akimbo Triggers, on every controller: the left trigger becomes the left
 * hand's own fire button, aim mode moves from the left trigger to the left
 * bumper, the left hand's fire mode button joins it there, the radial menu
 * moves from the bumper to D-pad up for the right hand's gun and D-pad down
 * for the left's, and D-pad left and right come off the C-buttons for the
 * weapon cycle and wheels. Off puts each of them back.
 *
 * D-pad right stays on the N64 D-pad right key, for the reason D-pad up
 * went to N64 D-pad up: the menus read them as right and left - see
 * bondmove.c and menu.c.
 *
 * D-pad down goes to the N64 D-pad down key, which a menu reads as down only
 * while the option is on (menu.c), since stock menus take down from C-down
 * and the keyboard's Q and middle mouse sit on N64 D-pad down as well.
 *
 * D-pad up goes to the N64 D-pad up key rather than to the radial menu's own
 * key, which is N64 D-pad down: the menus read N64 D-pad up as up, so a
 * D-pad up that sent D-pad down could not climb a menu. Stock gameplay
 * does nothing with N64 D-pad up, so the radial menu simply listens for it
 * as well while the option is on - see bondmove.c and activemenutick.c. The
 * first build of this bound it the other way; on takes it off that key too.
 * Nothing here runs at startup any more: the layout is baked into the PC
 * defaults (inputSetDefaultKeyBinds), so a config from that build is only
 * mended by resetting that player's binds, and what a player binds on the
 * Key Bindings pages is never rewritten behind their back.
 *
 * Only the buttons named are touched, so a controller the player has rebound
 * elsewhere keeps its other changes; and each move adds the new button only
 * when it is not already there, so applying the same state twice is harmless.
 */
void inputApplyAkimboTriggers(s32 on)
{
	s32 ctrl;

	for (ctrl = 0; ctrl < INPUT_MAX_CONTROLLERS; ++ctrl) {
		inputApplyAkimboTriggersCtrl(ctrl, on);
	}
}

static void inputApplyAkimboTriggersCtrl(s32 ctrl, s32 on)
{
	const u32 base = VK_JOY_BEGIN + ctrl * INPUT_MAX_CONTROLLER_BUTTONS;
	const u32 lt = base + (VK_JOY1_LTRIG - VK_JOY1_BEGIN);
	const u32 lb = base + SDL_CONTROLLER_BUTTON_LEFTSHOULDER;
	const u32 rb = base + SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
	const u32 dup = base + SDL_CONTROLLER_BUTTON_DPAD_UP;
	const u32 ddown = base + SDL_CONTROLLER_BUTTON_DPAD_DOWN;
	const u32 dleft = base + SDL_CONTROLLER_BUTTON_DPAD_LEFT;
	const u32 dright = base + SDL_CONTROLLER_BUTTON_DPAD_RIGHT;

	if (on) {
		inputRemoveBind(ctrl, CK_DPAD_D, lb);
		inputRemoveBind(ctrl, CK_DPAD_D, dup);
		inputRemoveBind(ctrl, CK_C_U, dup);
		// The hand menus are hold binds on the bumpers: holding RB past
		// the hold threshold opens the right hand's wheel, LB the left's,
		// while their tap binds (Fire Mode on the right, Fire Mode Left
		// on the left) pulse on release. D-pad up/down/left/right come
		// off the radial and C-buttons for good. (PD-Aim used to move
		// onto LB here; the two aim buttons merged into the Aim Mode
		// row's Fire Left bind, which the defaults keep on LT.)
		inputRemoveBind(ctrl, CK_DPAD_U, dup);
		inputRemoveBind(ctrl, CK_DPAD_U, dright); // where an old build put it
		inputEnsureBindHold(ctrl, CK_DPAD_U, rb);
		inputRemoveBind(ctrl, CK_C_D, ddown);
		inputRemoveBind(ctrl, CK_DPAD_D, ddown);
		inputRemoveBind(ctrl, CK_DPAD_D, dleft); // where an old build put it
		inputEnsureBindHold(ctrl, CK_DPAD_D, lb);
		inputEnsureBind(ctrl, CK_0040, lt);
		// The left hand's fire mode button is the left bumper. D-pad left
		// and right, which duplicated the stick's strafe, come off the
		// C-buttons and are left to the weapon cycle and wheels.
		inputRemoveBind(ctrl, CK_C_L, dleft);
		inputEnsureBind(ctrl, CK_0080, lb);
		inputRemoveBind(ctrl, CK_C_R, dright);
		inputRemoveBind(ctrl, CK_LTRIG, dright); // where an old build put it
		inputRemoveBind(ctrl, CK_0080, dleft); // where an old build put it
		inputEnsureBind(ctrl, CK_DPAD_R, dright);

		// The keyboard, which is player 1's, has no D-pad up key by
		// default: G opens the right hand's menu as Q opens the left's.
		// It is left alone when the player has given D-pad up a key of
		// their own, or has bound G to something else - a rebind must
		// not be undone by it
		if (ctrl == 0) {
			const u32 kbkey = VK_KEYBOARD_BEGIN + SDL_SCANCODE_G;
			s32 taken = 0;
			s32 b;
			u32 ck;

			for (b = 0; b < INPUT_MAX_BINDS; ++b) {
				if (binds[ctrl][CK_DPAD_U][b] && binds[ctrl][CK_DPAD_U][b] < VK_JOY_BEGIN) {
					taken = 1;
				}
			}

			for (ck = 0; ck < CK_TOTAL_COUNT; ++ck) {
				if (inputHasBind(ctrl, ck, kbkey)) {
					taken = 1;
				}
			}

			if (!taken) {
				inputKeyBind(ctrl, CK_DPAD_U, -1, kbkey);
			}
		}
	} else {
		if (ctrl == 0) {
			inputRemoveBind(ctrl, CK_DPAD_U, VK_KEYBOARD_BEGIN + SDL_SCANCODE_G);
		}

		inputRemoveBind(ctrl, CK_DPAD_D, dup);
		inputRemoveBind(ctrl, CK_DPAD_U, dup);
		inputRemoveBind(ctrl, CK_DPAD_U, rb);
		inputRemoveBind(ctrl, CK_DPAD_D, ddown);
		inputRemoveBind(ctrl, CK_DPAD_D, lb);
		inputRemoveBind(ctrl, CK_DPAD_D, dleft);
		inputEnsureBind(ctrl, CK_C_D, ddown);
		inputEnsureBind(ctrl, CK_DPAD_D, lb);
		inputEnsureBind(ctrl, CK_C_U, dup);
		inputRemoveBind(ctrl, CK_0080, lb);
		inputRemoveBind(ctrl, CK_0080, dleft);
		inputEnsureBind(ctrl, CK_C_L, dleft);
		inputRemoveBind(ctrl, CK_LTRIG, dright);
		inputRemoveBind(ctrl, CK_DPAD_R, dright);
		inputEnsureBind(ctrl, CK_C_R, dright);
	}
}

static s32 inputHasPadBind(s32 ctrl, u32 ck);

/**
 * The melee button's binds (prop.c): B on pads, R on player 1's keyboard.
 * The Melee row on the Key Bindings pages is a normal bind row, so these
 * moves are a starting layout, not a rule: applied when the option is
 * ticked and baked into the PC defaults, never at startup over whatever
 * the player has bound since.
 *
 * On: the pad's melee button is B, from the default table; RB is fire
 * mode's and never moves. The keyboard's R is the melee's key there.
 *
 * The keyboard's R joins the melee whatever the pad did. R only moves off
 * the dead slot the old default parked it in, or is given when it is bound
 * nowhere: a player who bound R themselves keeps it where they put it.
 *
 * Off: RB leaves the melee row, and goes back to fire mode if fire mode has
 * no controller button of its own - a hand-made fire mode bind is never
 * overwritten, and with the akimbo triggers on the D-pad holds it, so
 * nothing is moved at all.
 */
void inputApplyMeleeButton(s32 on)
{
	for (s32 ctrl = 0; ctrl < INPUT_MAX_CONTROLLERS; ++ctrl) {
		inputApplyMeleeButtonCtrl(ctrl, on);
	}
}

static void inputApplyMeleeButtonCtrl(s32 ctrl, s32 on)
{
	const u32 rb = VK_JOY_BEGIN + ctrl * INPUT_MAX_CONTROLLER_BUTTONS
			+ (SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);

	if (on) {
		// The pad's melee button is B, in the default table: RB is fire
		// mode and is never taken for the melee.

		// Player 1's keyboard. R sat in a slot the game never read; it
		// moves to the melee when that is where it is, or when it is
		// bound nowhere at all.
		if (ctrl == 0) {
			const u32 rkey = VK_KEYBOARD_BEGIN + SDL_SCANCODE_R;
			s32 wherewitis = -1;

			for (u32 ck = 0; ck < CK_TOTAL_COUNT; ++ck) {
				if (inputHasBind(ctrl, ck, rkey)) {
					wherewitis = ck;
				}
			}

			if (wherewitis == CK_X || wherewitis < 0) {
				if (wherewitis >= 0) {
					inputRemoveBind(ctrl, wherewitis, rkey);
				}

				inputEnsureBind(ctrl, CK_0200, rkey);
			}
		}
	} else if (inputHasBind(ctrl, CK_0200, rb)) {
		inputRemoveBind(ctrl, CK_0200, rb);

		if (!inputHasPadBind(ctrl, CK_LTRIG)) {
			inputEnsureBind(ctrl, CK_LTRIG, rb);
		}
	}
}

static s32 inputHasPadBind(s32 ctrl, u32 ck)
{
	for (s32 b = 0; b < INPUT_MAX_BINDS; ++b) {
		if (binds[ctrl][ck][b] >= VK_JOY_BEGIN) {
			return 1;
		}
	}

	return 0;
}

/**
 * Give player 1 back the pad buttons a cut pd.ini lost (inputParseBindString()).
 *
 * The cut kept the first key of every line, and in player 1's PC binds the
 * keyboard's comes first everywhere but A and the left stick click. So the
 * fingerprint is A still on the pad while Start, fire, the menus' accept and
 * cancel and all four D-pad directions have no pad button at all - nobody
 * binds a pad that way by hand. Each bind with no pad button then gets the PC
 * default's back, and keeps its keys; a line with a pad button is left alone.
 * Once mended the fingerprint is gone, so this does nothing on later starts.
 */
static void inputMendCutPadBinds(s32 ctrl)
{
	static const u32 cutcks[] = {
		CK_START, CK_ZTRIG, CK_ACCEPT, CK_CANCEL, CK_C_U, CK_C_D, CK_C_L, CK_C_R,
	};
	u32 defaults[CK_TOTAL_COUNT][INPUT_MAX_BINDS];
	u32 saved[CK_TOTAL_COUNT][INPUT_MAX_BINDS];
	s32 defaultsHold[CK_TOTAL_COUNT][INPUT_MAX_BINDS];
	s32 savedHold[CK_TOTAL_COUNT][INPUT_MAX_BINDS];
	s32 mended = 0;

	if (!inputHasPadBind(ctrl, CK_A)) {
		return;
	}

	for (u32 i = 0; i < sizeof(cutcks) / sizeof(cutcks[0]); ++i) {
		if (inputHasPadBind(ctrl, cutcks[i])) {
			return;
		}
	}

	memcpy(saved, binds[ctrl], sizeof(saved));
	memcpy(savedHold, bindHold[ctrl], sizeof(savedHold));
	inputSetDefaultKeyBinds(ctrl, 0);
	memcpy(defaults, binds[ctrl], sizeof(defaults));
	memcpy(defaultsHold, bindHold[ctrl], sizeof(defaultsHold));
	memcpy(binds[ctrl], saved, sizeof(saved));
	memcpy(bindHold[ctrl], savedHold, sizeof(savedHold));

	for (u32 ck = 0; ck < CK_TOTAL_COUNT; ++ck) {
		if (inputHasPadBind(ctrl, ck)) {
			continue;
		}

		for (s32 b = 0; b < INPUT_MAX_BINDS; ++b) {
			if (defaults[ck][b] >= VK_JOY_BEGIN) {
				const s32 slot = inputKeyBindSlot(ctrl, ck, -1, defaults[ck][b]);

				if (slot >= 0) {
					bindHold[ctrl][ck][slot] = defaultsHold[ck][b];
				}
				mended++;
			}
		}
	}

	sysLogPrintf(LOG_NOTE, "input: player %d's pad binds were cut down to A in pd.ini; %d put back from the PC defaults",
			ctrl + 1, mended);
}

static inline void inputLoadBinds(void)
{
	for (s32 i = 0; i < MAXCONTROLLERS; ++i) {
		for (u32 ck = 0; ck < CK_TOTAL_COUNT; ++ck) {
			inputParseBindString(i, ck, bindStrs[i][ck]);
		}

		if (i == 0) {
			inputMendCutPadBinds(i);
		}
	}

	bindsLoaded = 1;

	// bindStrs[] from binds[], so a save before exit writes what is in use
	inputSaveBinds();
}

s32 inputInit(void)
{
	if (g_NetDedicated) return 0;

	// Set SDL hints before initializing the controller subsystem.
	useHIDAPIActive = useHIDAPI;
	useRawInputActive = useRawInput;

	if (useHIDAPI) {
#if SDL_VERSION_ATLEAST(2, 0, 12)
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_GAMECUBE, "1");
#endif
#if SDL_VERSION_ATLEAST(2, 0, 14)
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5, "1");
#endif
#if SDL_VERSION_ATLEAST(2, 0, 22)
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "1");
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4, "1");
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_SWITCH, "1");
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_JOY_CONS, "1");
		// the two hints below enable Rumble and Motion Sensor for PS4/5 pads connected via bluetooth
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4_RUMBLE, "1");
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5_RUMBLE, "1");
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_STEAM, "1");
#endif
#if SDL_VERSION_ATLEAST(2, 23, 2)
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_COMBINE_JOY_CONS, "1");
#endif
#if SDL_VERSION_ATLEAST(2, 25, 1)
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS3, "1");
#endif
#if SDL_VERSION_ATLEAST(2, 26, 0)
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_WII, "1");
#endif
#if SDL_VERSION_ATLEAST(2, 30, 0)
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_STEAMDECK, "1");
#endif
	}
	if (useRawInput) {
		SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "1");
#ifdef SDL_HINT_JOYSTICK_RAWINPUT_CORRELATE_XINPUT
		SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT_CORRELATE_XINPUT, "1");
#elif defined(SDL_HINT_JOYSTICK_HIDAPI_CORRELATE_XINPUT)
		// old name for SDL_HINT_JOYSTICK_RAWINPUT_CORRELATE_XINPUT before SDL2.0.16
		SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_CORRELATE_XINPUT, "1");
#endif
	}

	if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER | SDL_INIT_HAPTIC)) {
		SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER | SDL_INIT_HAPTIC);
	}

	// try to load controller db from an external file in the save folder
	if (fsFileSize("$S/" CONTROLLERDB_FNAME)) {
		const char *dbpath = fsFullPath("$S/" CONTROLLERDB_FNAME);
		const s32 dbcount = SDL_GameControllerAddMappingsFromFile(dbpath);
		if (dbcount >= 0) {
			sysLogPrintf(LOG_NOTE, "input: added %d controller mappings from %s", dbcount, dbpath);
		}
	}

	inputInitAllControllers();

	// since the main event loop is elsewhere, we can receive some events we need using a watcher
	SDL_AddEventWatch(inputEventFilter, NULL);

	inputInitKeyNames();

	for (s32 i = 0; i < INPUT_MAX_CONTROLLERS; ++i) {
		inputSetDefaultKeyBinds(i, 0);
	}

	if (mouseLockMode != MLOCK_AUTO) {
		inputLockMouse(mouseLockMode);
	}

	// update the axis maps
	// NOTE: by default sticks get swapped for 1.2: "right stick" here means left stick on your controller
	for (s32 i = 0; i < INPUT_MAX_CONTROLLERS; ++i) {
		inputControllerSetSticksSwapped(i, padsCfg[i].swapSticks);
	}

	inputLoadBinds();

	// Explicitly stop text input to prevent key events being swallowed on certain Wayland systems
	inputStopTextInput();

	return connectedMask;
}

static inline s32 inputBindPressed(const s32 idx, const u32 ck)
{
	for (s32 i = 0; i < INPUT_MAX_BINDS; ++i) {
		if (binds[idx][ck][i]) {
			if (inputKeyPressed(binds[idx][ck][i])) {
				return 1;
			}
		}
	}
	return 0;
}

// as inputBindPressed(), leaving out the keyboard's keys: while text input is
// on they type, and a controller or the mouse still works the menus
static s32 inputBindPressedNotKeys(const s32 idx, const u32 ck)
{
	for (s32 i = 0; i < INPUT_MAX_BINDS; ++i) {
		const u32 vk = binds[idx][ck][i];

		if (vk >= VK_MOUSE_BEGIN && inputKeyPressed(vk)) {
			return 1;
		}
	}

	return 0;
}

// inputSetCancelExclusive(): the keys bound to cancel stand for cancel only,
// and stay so, once turned off, until each is let go
static s32 cancelExclusive[INPUT_MAX_CONTROLLERS];
static s32 cancelLatched[INPUT_MAX_CONTROLLERS];

void inputSetCancelExclusive(s32 idx, s32 on)
{
	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS) {
		return;
	}

	if (!on && cancelExclusive[idx]) {
		cancelLatched[idx] = 1;
	}

	cancelExclusive[idx] = !!on;
}

static s32 inputIsCancelKey(const s32 idx, const u32 vk)
{
	for (s32 i = 0; i < INPUT_MAX_BINDS; ++i) {
		if (binds[idx][CK_CANCEL][i] == vk) {
			return 1;
		}
	}

	return 0;
}

static s32 inputCancelKeyHeld(const s32 idx)
{
	return inputBindPressed(idx, CK_CANCEL);
}

/** Whether this key is bound as a hold bind anywhere for this player */
static s32 inputVkHasHoldBind(const s32 idx, const u32 vk)
{
	for (u32 ck = 0; ck < CK_TOTAL_COUNT; ++ck) {
		for (s32 b = 0; b < INPUT_MAX_BINDS; ++b) {
			if (bindHold[idx][ck][b] && binds[idx][ck][b] == vk) {
				return 1;
			}
		}
	}

	return 0;
}

/**
 * inputBindPressed() for the pad translation, with hold binds deferred.
 * A hold bind's bit arrives once its key has been held INPUT_BIND_HOLD_MS
 * (counted in inputUpdate). A tap bind sharing a key with a hold bind is
 * deferred with it: no bit while held, a latched pulse on an early release
 * that the next pad read consumes, nothing on a long hold - until the key
 * is let go nobody knows whether it was a tap or a hold. A tap bind whose
 * key carries no hold bind presses immediately. Modes mirror the variants
 * above: 0 normal, 1 leave out the keyboard's keys (typing), 2 leave out
 * cancel's.
 */
static s32 inputBindPressedPad(const s32 idx, const u32 ck, const s32 mode)
{
	for (s32 i = 0; i < INPUT_MAX_BINDS; ++i) {
		const u32 vk = binds[idx][ck][i];
		const s32 hold = bindHold[idx][ck][i];
		const s32 time = bindHoldTime[idx][ck][i];

		if (!vk) {
			continue;
		}
		if (mode == 1 && vk < VK_MOUSE_BEGIN) {
			continue;
		}
		if (mode == 2 && inputIsCancelKey(idx, vk)) {
			continue;
		}

		if (time == INPUT_BIND_HOLD_PULSE && !hold) {
			return 1;
		}

		if (!hold && !inputVkHasHoldBind(idx, vk)) {
			if (inputKeyPressed(vk)) {
				return 1;
			}
			continue;
		}

		if (hold && time >= INPUT_BIND_HOLD_CROSSED && inputKeyPressed(vk)) {
			return 1;
		}
	}

	return 0;
}

// The clock the hold timers run on: whole ms since the last inputUpdate,
// on the SDL tick (unsigned subtract, so its wrap is fine).
static u32 holdPrevTicks;

static s32 inputHoldFrameMs(void)
{
	const u32 now = SDL_GetTicks();
	s32 dt = holdPrevTicks ? (s32)(now - holdPrevTicks) : 0;

	holdPrevTicks = now;

	// One frame longer than 50ms (alt-tab, a hitch, a pause) must not cross
	// the threshold whole for a key that happened to be down across it
	if (dt > 50) {
		dt = 50;
	}

	return dt;
}

/**
 * Count hold-bind keys down in inputUpdate(): a shared key counts in ms
 * while held, crosses at INPUT_BIND_HOLD_MS, and a tap bind let go before
 * the crossing earns a pulse. The pulse is not timed out here - it stands
 * until a pad read consumes it (inputConsumeHoldPulses), because online the
 * pad is read once per net tick while this runs once per rendered frame.
 * A key pressed again before that read starts its count afresh: the old tap
 * and the new hold are the same finger, and the hold is what happens next.
 */
static void inputUpdateHoldTimers(const s32 dtMs)
{
	for (s32 idx = 0; idx < INPUT_MAX_CONTROLLERS; ++idx) {
		for (u32 ck = 0; ck < CK_TOTAL_COUNT; ++ck) {
			for (s32 b = 0; b < INPUT_MAX_BINDS; ++b) {
				const u32 vk = binds[idx][ck][b];
				s32 time = bindHoldTime[idx][ck][b];

				if (!vk) {
					bindHoldTime[idx][ck][b] = 0;
					continue;
				}
				if (time == INPUT_BIND_HOLD_PULSE) {
					if (!inputKeyPressed(vk)) {
						continue;
					}
					time = 0;
				}
				if (!bindHold[idx][ck][b] && !inputVkHasHoldBind(idx, vk)) {
					bindHoldTime[idx][ck][b] = 0;
					continue;
				}

				if (inputKeyPressed(vk)) {
					if (time < INPUT_BIND_HOLD_CROSSED) {
						time += dtMs > 0 ? dtMs : 1;
						if (time >= INPUT_BIND_HOLD_MS) {
							time = INPUT_BIND_HOLD_CROSSED;
						}
					}
				} else if (!bindHold[idx][ck][b] && time > 0 && time < INPUT_BIND_HOLD_CROSSED) {
					time = INPUT_BIND_HOLD_PULSE;
				} else {
					time = 0;
				}
				bindHoldTime[idx][ck][b] = time;
			}
		}
	}
}

/**
 * The pad read is the bind state's consumer: it takes the latched tap
 * pulse, and with it the tap's contkey bit for this one read. Offline that
 * is once a frame; online, once per net tick - which is why the pulse
 * latches here rather than lasting one inputUpdate.
 */
static void inputConsumeHoldPulses(const s32 idx)
{
	for (u32 ck = 0; ck < CK_TOTAL_COUNT; ++ck) {
		for (s32 b = 0; b < INPUT_MAX_BINDS; ++b) {
			if (bindHoldTime[idx][ck][b] == INPUT_BIND_HOLD_PULSE) {
				bindHoldTime[idx][ck][b] = 0;
			}
		}
	}
}

static u32 dpadBitsPrev[INPUT_MAX_CONTROLLERS];

static u32 inputDpadBitsNow(const s32 idx)
{
	u32 bits = 0;

	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS || !pads[idx]) {
		return 0;
	}

	if (SDL_GameControllerGetButton(pads[idx], SDL_CONTROLLER_BUTTON_DPAD_UP)) {
		bits |= U_JPAD;
	}
	if (SDL_GameControllerGetButton(pads[idx], SDL_CONTROLLER_BUTTON_DPAD_DOWN)) {
		bits |= D_JPAD;
	}
	if (SDL_GameControllerGetButton(pads[idx], SDL_CONTROLLER_BUTTON_DPAD_LEFT)) {
		bits |= L_JPAD;
	}
	if (SDL_GameControllerGetButton(pads[idx], SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) {
		bits |= R_JPAD;
	}

	return bits;
}

static u32 dpadEdgePending[INPUT_MAX_CONTROLLERS];
static u32 faceEdgePending[INPUT_MAX_CONTROLLERS];

// The frame counter inputUpdate() bumps once per rendered frame. The edge
// state read at tick rate - joyGetButtonsPressedThisFrame's buttonspressed
// (computed once per frame by joyConsumeSamples), the keyboard's vkFrameState
// and the physical D-pad/face latches above - is per frame, and online a
// frame can run several net ticks: readers that must see a press once, not
// once per tick, stamp this against what they last processed (the menu's
// inputframe does, menu.c).
static u32 s_InputFrameSeq = 0;

u32 inputFrameSeq(void)
{
	return s_InputFrameSeq;
}

u32 inputDpadButtons(s32 idx, u32 mask, s32 pressed)
{
	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS) {
		return 0;
	}

	if (pressed) {
		// Consume-on-read: edges latch in inputUpdate() at render rate
		// and are handed to the one menu read per tick, so a tap shorter
		// than a tick still registers exactly once.
		const u32 bits = dpadEdgePending[idx];

		dpadEdgePending[idx] = 0;
		return bits & mask;
	}

	return inputDpadBitsNow(idx) & mask;
}

void inputClearPadEdges(void)
{
	memset(dpadEdgePending, 0, sizeof(dpadEdgePending));
	memset(faceEdgePending, 0, sizeof(faceEdgePending));
}

static u32 faceBitsPrev[INPUT_MAX_CONTROLLERS];

static u32 inputPadFaceBitsNow(const s32 idx)
{
	u32 bits = 0;

	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS || !pads[idx]) {
		return 0;
	}

	if (SDL_GameControllerGetButton(pads[idx], SDL_CONTROLLER_BUTTON_A)) {
		bits |= A_BUTTON;
	}
	if (SDL_GameControllerGetButton(pads[idx], SDL_CONTROLLER_BUTTON_B)) {
		bits |= B_BUTTON;
	}

	return bits;
}

u32 inputPadFaceButtons(s32 idx, u32 mask, s32 pressed)
{
	u32 bits;

	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS) {
		return 0;
	}

	bits = inputPadFaceBitsNow(idx);

	if (pressed) {
		const u32 pending = faceEdgePending[idx];

		faceEdgePending[idx] = 0;
		return pending & mask;
	}

	return bits & mask;
}

static inline s32 inputAxisScale(s32 x, const s32 deadzone, const f32 scale)
{
	if (abs(x) < deadzone) {
		return 0;
	} else {
		// rescale to fit the non-deadzone range
		if (x < 0) {
			x += deadzone;
		} else {
			x -= deadzone;
		}
		x = x * 32768 / (32768 - deadzone);
		// scale with sensitivity
		x *= scale;
		return (x > 32767) ? 32767 : ((x < -32768) ? -32768 : x);
	}
}

/**
 * A physical axis's scale (SDL's axis number: 0/1 the left stick, 2/3 the
 * right), the Invert Right Stick X/Y toggles turning the right stick's round
 * as a negative RStickScaleX/Y does. They act on the stick, not the look: the
 * stick Swap Sticks gives the look to is the one they turn round, in every
 * mode, before anything is sent online; with Reverse Pitch (or GoldenEye's
 * LOOK UP/DOWN REVERSE) Invert Y cancels it out.
 */
static inline f32 inputAxisSens(const struct controllercfg *cfg, u32 axis)
{
	const f32 sens = cfg->sens[axis & 3];

	if (axis == 2 || axis == 3) {
		return cfg->invertR[axis - 2] ? -sens : sens;
	}

	return sens;
}

s32 inputReadController(s32 idx, OSContPad *npad)
{
	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS  || !npad) {
		return -1;
	}

	npad->button = 0;

	// Typing: the keyboard's keys are letters, not buttons. A controller
	// used to go dead as well, which left a pad player who had pressed TYPE
	// WITH KEYBOARD by mistake no way out of it but Escape.
	const s32 typing = textInput;

	if (cancelLatched[idx] && !inputCancelKeyHeld(idx)) {
		cancelLatched[idx] = 0;
	}

	const s32 cancelonly = cancelExclusive[idx] || cancelLatched[idx];

	for (u32 i = 0; i < CONT_NUM_BUTTONS; ++i) {
		const s32 pressed = typing ? inputBindPressedPad(idx, i, 1)
			: (cancelonly && i != CK_CANCEL)
			? inputBindPressedPad(idx, i, 2)
			: inputBindPressedPad(idx, i, 0);

		if (pressed) {
			npad->button |= 1U << i;
		}
	}

	// This read has taken the latched tap pulses of its own pad: they are
	// spent. Doing it here, not in the timer, is what keeps a tap made
	// between two net ticks from vanishing before any tick reads it.
	inputConsumeHoldPulses(idx);

	const s32 xdiff = typing ? inputBindPressedNotKeys(idx, CK_STICK_XPOS) - inputBindPressedNotKeys(idx, CK_STICK_XNEG)
		: inputBindPressed(idx, CK_STICK_XPOS) - inputBindPressed(idx, CK_STICK_XNEG);
	const s32 ydiff = typing ? inputBindPressedNotKeys(idx, CK_STICK_YPOS) - inputBindPressedNotKeys(idx, CK_STICK_YNEG)
		: inputBindPressed(idx, CK_STICK_YPOS) - inputBindPressed(idx, CK_STICK_YNEG);
	npad->stick_x = xdiff < 0 ? -0x80 : (xdiff > 0 ? 0x7F : 0);
	npad->stick_y = ydiff < 0 ? -0x80 : (ydiff > 0 ? 0x7F : 0);

	const struct controllercfg *cfg = &padsCfg[idx];

	if (cfg->cancelCButtons) {
		// opposite C buttons cancel each other out
		if ((npad->button & (L_CBUTTONS | R_CBUTTONS)) == (L_CBUTTONS | R_CBUTTONS)) {
			npad->button &= ~(L_CBUTTONS | R_CBUTTONS);
		}
		if ((npad->button & (U_CBUTTONS | D_CBUTTONS)) == (U_CBUTTONS | D_CBUTTONS)) {
			npad->button &= ~(U_CBUTTONS | D_CBUTTONS);
		}
	}

	if (!pads[idx]) {
		return 0;
	}

	s32 leftX = SDL_GameControllerGetAxis(pads[idx], cfg->axisMap[0][0]);
	s32 leftY = SDL_GameControllerGetAxis(pads[idx], cfg->axisMap[0][1]);
	s32 rightX = SDL_GameControllerGetAxis(pads[idx], cfg->axisMap[1][0]);
	s32 rightY = SDL_GameControllerGetAxis(pads[idx], cfg->axisMap[1][1]);

	leftX = inputAxisScale(leftX, cfg->deadzone[cfg->axisMap[0][0]], inputAxisSens(cfg, cfg->axisMap[0][0]));
	leftY = inputAxisScale(leftY, cfg->deadzone[cfg->axisMap[0][1]], inputAxisSens(cfg, cfg->axisMap[0][1]));
	rightX = inputAxisScale(rightX, cfg->deadzone[cfg->axisMap[1][0]], inputAxisSens(cfg, cfg->axisMap[1][0]));
	rightY = inputAxisScale(rightY, cfg->deadzone[cfg->axisMap[1][1]], inputAxisSens(cfg, cfg->axisMap[1][1]));

	if (!npad->stick_x && leftX) {
		npad->stick_x = leftX / 0x100;
	}

	s32 stickY = -leftY / 0x100;
	if (!npad->stick_y && stickY) {
		npad->stick_y = (stickY == 128) ? 127 : stickY;
	}

	if (cfg->stickCButtons) {
		// rstick emulates C buttons
		if (rightX < -0x4000) npad->button |= L_CBUTTONS;
		if (rightX > +0x4000) npad->button |= R_CBUTTONS;
		if (rightY < -0x4000) npad->button |= U_CBUTTONS;
		if (rightY > +0x4000) npad->button |= D_CBUTTONS;
		npad->rstick_x = 0;
		npad->rstick_y = 0;
	} else {
		// rstick is an analog input
		if (rightX) {
			npad->rstick_x = rightX / 0x100;
		}
		s32 rStickY = -rightY / 0x100;
		if (rStickY) {
			npad->rstick_y = (rStickY == 128) ? 127 : rStickY;
		}
	}

	return 0;
}

static void inputMouseApplyCursor(void)
{
	const s32 shown = mouseShowCursor && mouseHideFrames == 0;

	if (shown != mouseCursorShown) {
		mouseCursorShown = shown;
		SDL_ShowCursor(shown);
	}
}

static inline void inputUpdateMouse(void)
{
	s32 mx, my;
	mouseButtons = SDL_GetMouseState(&mx, &my);

	if (mouseWheel > 0) {
		mouseButtons |= WHEEL_UP_MASK;
	} else if (mouseWheel < 0) {
		mouseButtons |= WHEEL_DN_MASK;
	}

	mouseWheel = 0;

	s32 mdx = 0;
	s32 mdy = 0;
	SDL_GetRelativeMouseState(&mdx, &mdy);
	if (mouseLocked) {
		mouseDX = mdx;
		mouseDY = mdy;
	} else {
		mouseDX = mx - mouseX;
		mouseDY = my - mouseY;
	}

	mouseX = mx;
	mouseY = my;

	// if MLOCK_AUTO is enabled, disable cursor if mouse is unlocked
	// and we haven't moved it for a few seconds
	if (mouseLockMode == MLOCK_AUTO && !mouseLocked) {
		if (abs(mouseDX) > CURSOR_HIDE_THRESHOLD || abs(mouseDY) > CURSOR_HIDE_THRESHOLD) {
			if (!mouseShowCursor) {
				inputMouseShowCursor(1);
			}
		} else if (sysGetMicroseconds() > mouseCursorTime) {
			if (mouseShowCursor) {
				inputMouseShowCursor(0);
			}
		}
	}
}

void inputUpdate(void)
{
	if (g_NetDedicated) return;

	s_InputFrameSeq++;
	SDL_GameControllerUpdate();

	if (mouseEnabled) {
		inputUpdateMouse();
	}

	if (mouseHideFrames > 0) {
		mouseHideFrames--;
	}

	inputMouseApplyCursor();

	memcpy(vkLastFrameState, vkFrameState, sizeof(vkFrameState));

	for (u32 vk = VK_KEYBOARD_BEGIN; vk < VK_JOY_BEGIN; ++vk) {
		vkFrameState[vk] = inputKeyPressed(vk) != 0;
	}

	inputUpdateHoldTimers(inputHoldFrameMs());

	for (s32 idx = 0; idx < INPUT_MAX_CONTROLLERS; ++idx) {
		const u32 dpadNow = inputDpadBitsNow(idx);
		const u32 faceNow = inputPadFaceBitsNow(idx);

		dpadEdgePending[idx] |= dpadNow & ~dpadBitsPrev[idx];
		faceEdgePending[idx] |= faceNow & ~faceBitsPrev[idx];
		dpadBitsPrev[idx] = dpadNow;
		faceBitsPrev[idx] = faceNow;
	}
}

s32 inputControllerConnected(s32 idx)
{
	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS) {
		return 0;
	}
	return pads[idx] || (connectedMask & (1 << idx));
}

s32 inputRumbleSupported(s32 idx)
{
	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS) {
		return 0;
	}
	return padsCfg[idx].rumbleOn;
}

void inputRumble(s32 idx, f32 strength, f32 time)
{
	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS || !pads[idx]) {
		return;
	}

	if (padsCfg[idx].rumbleScale <= 0.f) {
		return;
	}

	if (padsCfg[idx].rumbleOn) {
		strength *= padsCfg[idx].rumbleScale;
		if (strength <= 0.f) {
			strength = 0.f;
			time = 0.f;
		} else {
			strength *= 65535.f;
			time *= 1000.f;
		}
		SDL_GameControllerRumble(pads[idx], (u16)strength, (u16)strength, (u32)time);
	}
}

f32 inputRumbleGetStrength(s32 cidx)
{
	return padsCfg[cidx].rumbleScale;
}

void inputRumbleSetStrength(s32 cidx, f32 val)
{
	padsCfg[cidx].rumbleScale = val;
}

s32 inputControllerMask(void)
{
	return connectedMask;
}

s32 inputControllerGetSticksSwapped(s32 cidx)
{
	return padsCfg[cidx].swapSticks;
}

void inputControllerSetSticksSwapped(s32 cidx, s32 swapped)
{
	padsCfg[cidx].swapSticks = swapped;
	if (swapped) {
		padsCfg[cidx].axisMap[0][0] = SDL_CONTROLLER_AXIS_RIGHTX;
		padsCfg[cidx].axisMap[0][1] = SDL_CONTROLLER_AXIS_RIGHTY;
		padsCfg[cidx].axisMap[1][0] = SDL_CONTROLLER_AXIS_LEFTX;
		padsCfg[cidx].axisMap[1][1] = SDL_CONTROLLER_AXIS_LEFTY;
	} else {
		padsCfg[cidx].axisMap[0][0] = SDL_CONTROLLER_AXIS_LEFTX;
		padsCfg[cidx].axisMap[0][1] = SDL_CONTROLLER_AXIS_LEFTY;
		padsCfg[cidx].axisMap[1][0] = SDL_CONTROLLER_AXIS_RIGHTX;
		padsCfg[cidx].axisMap[1][1] = SDL_CONTROLLER_AXIS_RIGHTY;
	}
}

s32 inputControllerGetDualAnalog(s32 cidx)
{
	return !padsCfg[cidx].stickCButtons;
}

void inputControllerSetDualAnalog(s32 cidx, s32 enable)
{
	padsCfg[cidx].stickCButtons = !enable;
}

s32 inputGetUseHIDAPI(void)
{
	return useHIDAPI;
}

s32 inputGetUseHIDAPIActive(void)
{
	return useHIDAPIActive;
}

void inputSetUseHIDAPI(s32 use)
{
	useHIDAPI = !!use;
}

s32 inputGetUseRawInput(void)
{
	return useRawInput;
}

s32 inputGetUseRawInputActive(void)
{
	return useRawInputActive;
}

void inputSetUseRawInput(s32 use)
{
	useRawInput = !!use;
}

s32 inputControllerGetCancelCButtons(s32 cidx)
{
	return padsCfg[cidx].cancelCButtons;
}

void inputControllerSetCancelCButtons(s32 cidx, s32 cancel)
{
	padsCfg[cidx].cancelCButtons = cancel;
}

f32 inputControllerGetAxisScale(s32 cidx, s32 stick, s32 axis)
{
	return padsCfg[cidx].sens[stick * 2 + axis];
}

void inputControllerSetAxisScale(s32 cidx, s32 stick, s32 axis, f32 value)
{
	padsCfg[cidx].sens[stick * 2 + axis] = value;
}

s32 inputControllerGetRightStickInverted(s32 cidx, s32 axis)
{
	return padsCfg[cidx].invertR[axis & 1];
}

void inputControllerSetRightStickInverted(s32 cidx, s32 axis, s32 inverted)
{
	padsCfg[cidx].invertR[axis & 1] = inverted ? 1 : 0;
}

f32 inputControllerGetAxisDeadzone(s32 cidx, s32 stick, s32 axis)
{
	return (f32)padsCfg[cidx].deadzone[stick * 2 + axis] / 32767.f;
}

void inputControllerSetAxisDeadzone(s32 cidx, s32 stick, s32 axis, f32 value)
{
	padsCfg[cidx].deadzone[stick * 2 + axis] = value * 32767.f;
}

s32 inputGetConnectedControllers(s32 *out)
{
	s32 count = 0;

	for (s32 jidx = 0; jidx < numJoysticks; ++jidx) {
		if (SDL_IsGameController(jidx)) {
			if (out && count < INPUT_MAX_CONNECTED_CONTROLLERS) {
				out[count] = SDL_JoystickGetDeviceInstanceID(jidx);
			}
			++count;
		}
	}

	return count;
}

s32 inputGetAssignedControllerId(s32 cidx)
{
	if (cidx < 0 || cidx >= INPUT_MAX_CONTROLLERS) {
		return -1;
	}

	if (pads[cidx] == NULL) {
		return -1;
	}

	return inputControllerGetId(pads[cidx]);
}

const char *inputGetConnectedControllerName(s32 id)
{
	static char fullName[256];

	if (id < 0) {
		return "Invalid";
	}

	const s32 jidx = inputDeviceIndexFromId(id);
	if (jidx < 0) {
		return "Invalid";
	}

	const char *name = SDL_GameControllerNameForIndex(jidx);
	if (!name || !name[0]) {
		name = "Unnamed Controller";
	}

	snprintf(fullName, sizeof(fullName), "%d: %s", jidx, name);

	// replace non-ascii chars with spaces
	for (char *p = fullName; *p; ++p) {
		if ((u32)*p >= 0x7f) {
			*p = ' ';
		}
	}

	return fullName;
}

s32 inputAssignController(s32 cidx, s32 id)
{
	if (cidx < 0 || cidx >= INPUT_MAX_CONTROLLERS) {
		return 0;
	}

	if (id < 0) {
		// close current controller, if any
		if (pads[cidx]) {
			inputCloseController(cidx);
			return 1;
		}
		return 0;
	}

	const s32 jidx = inputDeviceIndexFromId(id);
	if (jidx < 0 || jidx >= SDL_NumJoysticks() || !SDL_IsGameController(jidx)) {
		return 0;
	}

	// try to unassign any other instances of this controller
	for (s32 i = 0; i < INPUT_MAX_CONTROLLERS; ++i) {
		if (pads[i] && inputControllerGetId(pads[i]) == id) {
			inputCloseController(i);
			pads[i] = NULL;
			padsCfg[i].deviceIndex = -1;
		}
	}

	SDL_GameController *newpad = SDL_GameControllerOpen(jidx);
	if (!newpad) {
		return 0;
	}

	if (pads[cidx]) {
		inputCloseController(cidx);
	}

	pads[cidx] = newpad;
	inputInitController(cidx, id);

	return 1;
}

void inputKeyBind(s32 idx, u32 ck, s32 bind, u32 vk)
{
	inputKeyBindSlot(idx, ck, bind, vk);
}

s32 inputBindIsHold(s32 idx, u32 ck, s32 bind)
{
	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS || bind < 0 || bind >= INPUT_MAX_BINDS || ck >= CK_TOTAL_COUNT) {
		return 0;
	}

	return bindHold[idx][ck][bind];
}

void inputSetBindHold(s32 idx, u32 ck, s32 bind, s32 hold)
{
	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS || bind < 0 || bind >= INPUT_MAX_BINDS || ck >= CK_TOTAL_COUNT) {
		return;
	}

	bindHold[idx][ck][bind] = !!hold;
	bindHoldTime[idx][ck][bind] = 0;
}

const u32 *inputKeyGetBinds(s32 idx, u32 ck)
{
	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS || ck >= CK_TOTAL_COUNT) {
		return NULL;
	}
	return binds[idx][ck];
}

/**
 * Which family a binding belongs to: keyboard and mouse, or controller.
 *
 * The code says it, because the vk space is laid out by device - scancodes, then
 * the mouse buttons from VK_MOUSE_BEGIN, then each controller's buttons from
 * VK_JOY_BEGIN - so this is arithmetic rather than a table that could fall
 * behind a new button. -1 is "nothing", which is not the same question as
 * "neither family": an empty slot must not answer as though it were waiting for
 * one device or the other, or a page looking for its own slot would overwrite it
 * by accident.
 */
s32 inputBindFamily(u32 vk)
{
	if (vk == 0 || vk >= VK_TOTAL_COUNT) {
		return -1;
	}

	return (vk >= VK_JOY_BEGIN) ? INPUT_BIND_FAMILY_CONTROLLER : INPUT_BIND_FAMILY_KEYBOARD;
}

/**
 * The slot to read or write for one family, out of a command's four.
 *
 * A command holds INPUT_MAX_BINDS bindings of any devices mixed in any order,
 * and nothing records which slot is whose - so a page that shows one device has
 * to ask this instead of assuming slot 0 is the keyboard's. The family's own
 * slot first, so rebinding a pad button replaces it; then an empty one, so a
 * second binding is added without a player choosing a slot number; then -1, which
 * is the state where all four are taken by the other family and the player has
 * to make room by deleting one.
 */
s32 inputBindFamilySlot(const u32 *binds, s32 family)
{
	if (binds == NULL || (family != INPUT_BIND_FAMILY_KEYBOARD && family != INPUT_BIND_FAMILY_CONTROLLER)) {
		return -1;
	}

	for (s32 i = 0; i < INPUT_MAX_BINDS; i++) {
		if (inputBindFamily(binds[i]) == family) {
			return i;
		}
	}

	for (s32 i = 0; i < INPUT_MAX_BINDS; i++) {
		if (binds[i] == 0) {
			return i;
		}
	}

	return -1;
}

static s32 s_BindTestChecks;
static s32 s_BindTestFailed;

static void inputBindTestCheck(const char *name, s32 pass)
{
	s_BindTestChecks++;

	if (!pass) {
		s_BindTestFailed++;
	}

	sysLogPrintf(LOG_NOTE, "bindfamilies test: %s %s", pass ? "ok" : "FAIL", name);
}

/**
 * The families and the slot choice, over arrays built here.
 *
 * Nothing global is touched: the two functions take the four slots as a
 * parameter, so the test cannot disturb a player's real bindings or need a
 * scratch save file - which is the whole reason they take an array rather than a
 * player index.
 */
void inputBindsSelfTest(void)
{
	const u32 kb[INPUT_MAX_BINDS] = { VK_LSHIFT, VK_MOUSE_LEFT, 0, 0 };
	const u32 padfirst[INPUT_MAX_BINDS] = { VK_JOY1_LTRIG, 0, 0, 0 };
	const u32 mixed[INPUT_MAX_BINDS] = { VK_LSHIFT, VK_JOY1_RTRIG, 0, 0 };
	const u32 full[INPUT_MAX_BINDS] = { VK_LSHIFT, VK_SPACE, VK_MOUSE_RIGHT, VK_LALT };

	inputBindTestCheck("nothing is no family", inputBindFamily(0) == -1);
	inputBindTestCheck("a key is the keyboard's", inputBindFamily(VK_LSHIFT) == INPUT_BIND_FAMILY_KEYBOARD);
	inputBindTestCheck("a mouse button is too", inputBindFamily(VK_MOUSE_LEFT) == INPUT_BIND_FAMILY_KEYBOARD);
	inputBindTestCheck("a pad button is the controller's",
			inputBindFamily(VK_JOY1_LTRIG) == INPUT_BIND_FAMILY_CONTROLLER);

	inputBindTestCheck("a family reads its own slot, not the first one",
			inputBindFamilySlot(mixed, INPUT_BIND_FAMILY_CONTROLLER) == 1
			&& inputBindFamilySlot(mixed, INPUT_BIND_FAMILY_KEYBOARD) == 0);

	inputBindTestCheck("with none of its own it takes the first empty slot",
			inputBindFamilySlot(padfirst, INPUT_BIND_FAMILY_KEYBOARD) == 1);

	inputBindTestCheck("and asks for room when the other family has it all",
			inputBindFamilySlot(full, INPUT_BIND_FAMILY_CONTROLLER) == -1);

	inputBindTestCheck("and never invents a slot out of an empty array",
			inputBindFamilySlot(NULL, INPUT_BIND_FAMILY_KEYBOARD) == -1
			&& inputBindFamilySlot(kb, 7) == -1);

	if (s_BindTestFailed == 0) {
		sysLogPrintf(LOG_NOTE, "bindfamilies test: all %d checks as expected", s_BindTestChecks);
	} else {
		sysLogPrintf(LOG_NOTE, "bindfamilies test: %d of %d CHECKS FAILED", s_BindTestFailed, s_BindTestChecks);
	}
}

// a key held down by a test (inputTestHoldKey: netplay's --net-test-hold-key),
// as if a player held it, through everything a real key goes through
static u32 testHeldKey = 0;

void inputTestHoldKey(u32 vk)
{
	testHeldKey = vk;
}

s32 inputKeyPressed(u32 vk)
{
	if (vk >= VK_KEYBOARD_BEGIN && vk < VK_MOUSE_BEGIN) {
		const u8 *state = SDL_GetKeyboardState(NULL);
		const u32 sc = vk - VK_KEYBOARD_BEGIN;
		const s32 down = state[sc] || (testHeldKey && vk == testHeldKey);

		if (keyLatched[sc]) {
			if (down) {
				return 0;
			}

			keyLatched[sc] = 0;
		}

		return down;
	}

	if (vk >= VK_MOUSE_BEGIN && vk < VK_JOY_BEGIN) {
		return (mouseButtons & SDL_BUTTON(vk - VK_MOUSE_BEGIN + 1)) != 0;
	}

	if (vk >= VK_JOY_BEGIN && vk < VK_TOTAL_COUNT) {
		vk -= VK_JOY_BEGIN;
		const s32 idx = vk / INPUT_MAX_CONTROLLER_BUTTONS;
		if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS || !pads[idx]) {
			return 0;
		}
		vk = vk % INPUT_MAX_CONTROLLER_BUTTONS;
		// triggers
		if (vk == 30 || vk == 31) {
			const s32 trig = SDL_CONTROLLER_AXIS_TRIGGERLEFT + vk - 30;
			return SDL_GameControllerGetAxis(pads[idx], trig) > TRIG_THRESHOLD;
		}
		return SDL_GameControllerGetButton(pads[idx], vk);
	}

	return 0;
}

s32 inputKeyJustPressed(u32 vk)
{
	const s8 pressed = inputKeyPressed(vk);
	const s32 result = pressed && !vkPrevState[vk];
	vkPrevState[vk] = pressed;
	return result;
}

s32 inputKeyPressedThisFrame(u32 vk)
{
	if (vk < VK_KEYBOARD_BEGIN || vk >= VK_JOY_BEGIN) {
		return 0;
	}

	return vkFrameState[vk] && !vkLastFrameState[vk];
}

static inline u32 inputContToContKey(const u32 cont)
{
	if (cont == 0) {
		return 0;
	}
	// just a log2 to convert CONT_* to their indices
	return 32 - __builtin_clz(cont - 1);
}

s32 inputButtonPressed(s32 idx, u32 contbtn)
{
	if (idx < 0 || idx >= INPUT_MAX_CONTROLLERS) {
		return 0;
	}

	return inputBindPressed(idx, inputContToContKey(contbtn));
}

void inputLockMouse(s32 lock)
{
	mouseLocked = !!lock;
	SDL_SetRelativeMouseMode(mouseLocked);
}

s32 inputMouseIsLocked(void)
{
	return mouseLocked;
}

s32 inputMouseGetPosition(s32 *x, s32 *y)
{
	if (x) *x = mouseX * videoGetNativeWidth() / videoGetWindowWidth();
	if (y) *y = mouseY * videoGetNativeHeight() / videoGetWindowHeight();
	return (mouseDX != 0 || mouseDY != 0);
}

void inputMouseGetRawDelta(s32 *dx, s32 *dy)
{
	if (dx) *dx = mouseDX;
	if (dy) *dy = mouseDY;
}

void inputMouseGetScaledDelta(f32* dx, f32* dy)
{
	f32 mdx = 0.f, mdy = 0.f;
	s32 rawdx = mouseDX, rawdy = mouseDY;
	if (g_NetMode != NETMODE_NONE) netInputMouseRaw(&rawdx, &rawdy);
	if (mouseLocked) {
		mdx = rawdx * (0.022f / 3.5f) * mouseSensX;
		mdy = rawdy * (0.022f / 3.5f) * mouseSensY;
	}
	if (dx) *dx = mdx;
	if (dy) *dy = mdy;
}

void inputMouseGetAbsScaledDelta(f32* dx, f32* dy)
{
	f32 mdx = 0.f, mdy = 0.f;
	s32 rawdx = mouseDX, rawdy = mouseDY;
	if (g_NetMode != NETMODE_NONE) netInputMouseRaw(&rawdx, &rawdy);
	if (mouseLocked) {
		mdx = rawdx * (0.022f / 3.5f) * fabsf(mouseSensX);
		mdy = rawdy * (0.022f / 3.5f) * fabsf(mouseSensY);
	}
	if (dx) *dx = mdx;
	if (dy) *dy = mdy;
}

void inputMouseGetSpeed(f32 *x, f32 *y)
{
	*x = mouseSensX;
	*y = mouseSensY;
}

void inputMouseSetSpeed(f32 x, f32 y)
{
	mouseSensX = x;
	mouseSensY = y;
}

s32 inputMouseIsEnabled(void)
{
	return mouseEnabled;
}

void inputMouseEnable(s32 enabled)
{
	mouseEnabled = !!enabled;
	if (!mouseEnabled && mouseLockMode != MLOCK_ON && mouseLocked) {
		inputLockMouse(0);
	}
}

s32 inputAutoLockMouse(s32 wantlock)
{
	if (mouseEnabled && mouseLockMode == MLOCK_AUTO) {
		inputLockMouse(wantlock);
		return 1;
	}
	return 0;
}

void inputMouseShowCursor(s32 show)
{
	mouseShowCursor = !!show;
	mouseCursorShown = mouseShowCursor && mouseHideFrames == 0;
	SDL_ShowCursor(mouseCursorShown);
	if (show) {
		mouseCursorTime = sysGetMicroseconds() + CURSOR_HIDE_TIME;
	}
}

void inputMouseHideCursorThisFrame(void)
{
	// two, as a frame's inputUpdate() may come before or after the asking
	mouseHideFrames = 2;
	inputMouseApplyCursor();
}

s32 inputGetMouseLockMode(void)
{
	return mouseLockMode;
}

void inputSetMouseLockMode(s32 lockmode)
{
	mouseLockMode = lockmode;
	if (lockmode == MLOCK_ON) {
		inputLockMouse(1);
	} else {
		inputLockMouse(0);
	}
}

const char *inputGetContKeyName(u32 ck)
{
	if (ck >= CK_TOTAL_COUNT) {
		return "";
	}
	return ckNames[ck];
}

s32 inputGetContKeyByName(const char *name)
{
	for (u32 i = 0; i < CK_TOTAL_COUNT; ++i) {
		if (!strcmp(name, ckNames[i])) {
			return i;
		}
	}
	sysLogPrintf(LOG_WARNING, "unknown bind name: `%s`", name);
	return -1;
}

const char *inputGetKeyName(s32 vk)
{
	if (vk < 0 || vk >= VK_TOTAL_COUNT) {
		vk = 0;
	}
	if (!vkNames[vk][0]) {
		snprintf(vkNames[vk], sizeof(vkNames[vk]), "UNKNOWN%d", vk);
	}
	return vkNames[vk];
}

s32 inputGetKeyByName(const char *name)
{
	s32 start = 0;
	s32 end = 0;

	if (!strncmp(name, "JOY", 3) && isdigit(name[3])) {
		const s32 idx = name[3] - '1';
		if (idx >= 0 && idx < INPUT_MAX_CONTROLLERS) {
			start = VK_JOY1_BEGIN + idx * INPUT_MAX_CONTROLLER_BUTTONS;
			end = start + INPUT_MAX_CONTROLLER_BUTTONS;
		}
	} else if (!strncmp(name, "MOUSE", 5)) {
		start = VK_MOUSE_BEGIN;
		end = VK_JOY1_BEGIN;
	} else if (!strncmp(name, "UNKNOWN", 7) && isdigit(name[7])) {
		const s32 key = atoi(name + 7);
		if (key >= 0 && key < VK_TOTAL_COUNT) {
			return key;
		}
	} else {
		end = VK_MOUSE_BEGIN;
	}

	for (s32 i = start; i < end; ++i) {
		if (!strcmp(vkNames[i], name)) {
			return i;
		}
	}

	sysLogPrintf(LOG_WARNING, "unknown key name: `%s`", name);

	return -1;
}

void inputClearLastKey(void)
{
	lastKey = 0;
}

s32 inputGetLastKey(void)
{
	return lastKey;
}

void inputStartTextInput(void)
{
	textQueueLen = 0;
	lastKey = 0;
	textInput = 1;
	SDL_StartTextInput();
}

/**
 * Done with the character inputGetLastTextChar() answered: the next one typed,
 * if any, is the one it answers now.
 */
void inputClearLastTextChar(void)
{
	if (textQueueLen > 0) {
		textQueueHead = (textQueueHead + 1) % TEXT_QUEUE_SIZE;
		textQueueLen--;
	}
}

char inputGetLastTextChar(void)
{
	return textQueueLen > 0 ? textQueue[textQueueHead] : 0;
}

s32 inputTextCharAllowed(const char ch, const s32 charset)
{
	switch (charset) {
	case INPUT_TEXT_OSK:
		return isalnum((u8)ch) || ch == ' ' || ch == '?' || ch == '!' || ch == '.';
	case INPUT_TEXT_NAME:
		return isalnum((u8)ch) || ch == '_' || ch == '.' || ch == '-';
	case INPUT_TEXT_DIGITS:
		return ch >= '0' && ch <= '9';
	case INPUT_TEXT_ADDRESS:
		return isalnum((u8)ch) || ch == '.' || ch == ':' || ch == '-' || ch == '[' || ch == ']' || ch == ' ';
	default:
		return isprint((u8)ch);
	}
}

s32 inputTextHandler(char *out, const u32 outSize, s32 *curCol, s32 charset)
{
	const s32 ctrlHeld = inputGetKeyModState() & KM_CTRL;

	if (!ctrlHeld) {
		const char chr = inputGetLastTextChar();
		inputClearLastTextChar();
		const s32 valid = chr && inputTextCharAllowed(chr, charset);
		if (valid) {
			if (*curCol < outSize - 1) {
				out[(*curCol)++] = chr;
				out[*curCol] = '\0';
			}
		}
	}

	const s32 key = inputGetLastKey();
	inputClearLastKey();
	if (ctrlHeld && (key == VK_A + ('v' - 'a'))) {
		// CTRL+V; paste from clipboard
		const char *clip = inputGetClipboard();
		if (clip) {
			const s32 remain = outSize - *curCol - 1;
			inputClearClipboard();
			*curCol += snprintf(out + *curCol, remain, "%s", clip);
			if (*curCol > outSize) {
				*curCol = outSize;
			}
		}
	} else if (key == VK_BACKSPACE) {
		if (*curCol) {
			out[--*curCol] = '\0';
		} else {
			out[0] = '\0';
		}
	} else if (key == VK_RETURN || key == VK_KEYBOARD_BEGIN + SDL_SCANCODE_KP_ENTER) {
		// OK. Upstream took this out (ccb3c8668) because the Enter went on to
		// press the menu under the keyboard as well; keys held as typing
		// stops are latched now (inputStopTextInput), and Enter's repeats
		// are not presses (inputEventFilter).
		if (out[0] && *curCol) {
			return 1;
		}
	} else if (key == VK_ESCAPE) {
		return -1;
	}

	return 0;
}

void inputClearClipboard(void)
{
	if (clipboardText) {
		SDL_free(clipboardText);
		clipboardText = NULL;
	}
}

const char *inputGetClipboard(void)
{
	if (!clipboardText) {
		char *text = SDL_GetClipboardText();
		if (text) {
			clipboardText = text;
			// remove non-printable and multibyte chars
			for (; *text; ++text) {
				if ((u8)*text < 0x20 || (u8)*text >= 0x7F) {
					*text = '?';
				}
			}
		}
	}
	return clipboardText;
}

void inputStopTextInput(void)
{
	SDL_StopTextInput();

	if (textInput) {
		const u8 *state = SDL_GetKeyboardState(NULL);

		for (u32 sc = 0; sc < sizeof(keyLatched); ++sc) {
			keyLatched[sc] = state[sc] != 0;
		}
	}

	textInput = 0;
}

s32 inputIsTextInputActive(void)
{
	return textInput;
}

s32 inputLastPressWasKeyboard(void)
{
	return lastPressKeyboard;
}

u32 inputGetKeyModState(void)
{
	return SDL_GetModState();
}

PD_CONSTRUCTOR static void inputConfigInit(void)
{
	configRegisterInt("Input.MouseEnabled", &mouseEnabled, 0, 1);
	configRegisterInt("Input.MouseLockMode", &mouseLockMode, MLOCK_OFF, MLOCK_AUTO);
	configRegisterFloat("Input.MouseSpeedX", &mouseSensX, -30.f, 30.f);
	configRegisterFloat("Input.MouseSpeedY", &mouseSensY, -30.f, 30.f);
	configRegisterInt("Input.FakeGamepads", &fakeControllers, 0, 4);
	configRegisterInt("Input.FirstGamepadNum", &firstController, 0, 3);
	configRegisterInt("Input.UseHIDAPI", &useHIDAPI, 0, 1);
	configRegisterInt("Input.UseRawInput", &useRawInput, 0, 1);

	char secname[] = "Input.Player1.Binds";
	char keyname[256] = { 0 };
	for (s32 c = 0; c < MAXCONTROLLERS; ++c) {
		secname[12] = '1' + c;
		secname[13] = '\0';
		configRegisterFloat(strFmt("%s.RumbleScale", secname), &padsCfg[c].rumbleScale, 0.f, 1.f);
		configRegisterInt(strFmt("%s.LStickDeadzoneX", secname), &padsCfg[c].deadzone[0], 0, 32767);
		configRegisterInt(strFmt("%s.LStickDeadzoneY", secname), &padsCfg[c].deadzone[1], 0, 32767);
		configRegisterInt(strFmt("%s.RStickDeadzoneX", secname), &padsCfg[c].deadzone[2], 0, 32767);
		configRegisterInt(strFmt("%s.RStickDeadzoneY", secname), &padsCfg[c].deadzone[3], 0, 32767);
		configRegisterFloat(strFmt("%s.LStickScaleX", secname), &padsCfg[c].sens[0], -10.f, 10.f);
		configRegisterFloat(strFmt("%s.LStickScaleY", secname), &padsCfg[c].sens[1], -10.f, 10.f);
		configRegisterFloat(strFmt("%s.RStickScaleX", secname), &padsCfg[c].sens[2], -10.f, 10.f);
		configRegisterFloat(strFmt("%s.RStickScaleY", secname), &padsCfg[c].sens[3], -10.f, 10.f);
		configRegisterInt(strFmt("%s.InvertRStickX", secname), &padsCfg[c].invertR[0], 0, 1);
		configRegisterInt(strFmt("%s.InvertRStickY", secname), &padsCfg[c].invertR[1], 0, 1);
		configRegisterInt(strFmt("%s.StickCButtons", secname), &padsCfg[c].stickCButtons, 0, 1);
		configRegisterInt(strFmt("%s.CancelCButtons", secname), &padsCfg[c].cancelCButtons, 0, 1);
		configRegisterInt(strFmt("%s.SwapSticks", secname), &padsCfg[c].swapSticks, 0, 1);
		configRegisterInt(strFmt("%s.ControllerIndex", secname), &padsCfg[c].deviceIndex, -1, 0x7FFFFFFF);
		secname[13] = '.';
		for (u32 ck = 0; ck < CK_TOTAL_COUNT; ++ck) {
			snprintf(keyname, sizeof(keyname), "%s.%s", secname, inputGetContKeyName(ck));
			configRegisterString(keyname, bindStrs[c][ck], MAX_BIND_STR);
		}
	}
}
