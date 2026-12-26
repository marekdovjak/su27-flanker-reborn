"""A gamepad for Android's `uinput -` (its shell may make one): the device as the system knows it, then a script.

    python -I tools/android/pad.py xbox|dualsense STEP... | adb shell uinput -

A step: a number is a wait in seconds, `a` a button pressed for 0.4 of a second (a b x y lb rb ls rs back start up down
left right), `NAME=VALUE` an axis put and left there (lx ly rx ry -100..100, right and down positive; lt rt
0..100), `NAME+` and `NAME-` a button held and let go. The device goes with the end of the script.

The codes are Linux', as the system's own layouts for the two pads read them (/system/usr/keylayout: an Xbox One's by
Bluetooth, a DualSense's with the kernel's driver for it, CONFIG_HID_PLAYSTATION; without it the system takes another
layout): so the way of a real pad through the system and SDL is tried, not a real pad.
"""
import json
import sys

PADS = {
    "xbox": {
        "name": "Xbox Wireless Controller", "vid": 0x045E, "pid": 0x02FD,
        "keys": {"a": 304, "b": 305, "x": 307, "y": 308, "lb": 310, "rb": 311, "back": 158, "start": 315, "ls": 317,
                 "rs": 318},
        "axes": {"lx": 0, "ly": 1, "rx": 2, "ry": 5, "lt": 10, "rt": 9}, "stick": (-32768, 32767), "trigger": 1023,
    },
    "dualsense": {
        "name": "Wireless Controller", "vid": 0x054C, "pid": 0x0CE6,
        "keys": {"a": 304, "b": 305, "y": 307, "x": 308, "lb": 310, "rb": 311, "back": 314, "start": 315, "ls": 317,
                 "rs": 318},
        "axes": {"lx": 0, "ly": 1, "rx": 3, "ry": 4, "lt": 2, "rt": 5}, "stick": (0, 255), "trigger": 255,
    },
}
HAT = {"left": (16, -1), "right": (16, 1), "up": (17, -1), "down": (17, 1)}
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT = 100, 101, 103


def main() -> int:
    if len(sys.argv) < 2 or sys.argv[1] not in PADS:
        print(__doc__, file=sys.stderr)
        return 2
    pad = PADS[sys.argv[1]]
    low, high = pad["stick"]
    middle = (low + high + 1) // 2

    def say(command, **more):
        print(json.dumps({"id": 1, "command": command, **more}))

    def put(kind, code, value):
        say("inject", events=[kind, code, value, EV_SYN, 0, 0])

    def button(name, down):
        if name in HAT:
            code, value = HAT[name]
            put(EV_ABS, code, value if down else 0)
        else:
            put(EV_KEY, pad["keys"][name], 1 if down else 0)

    info = {}
    for name, code in pad["axes"].items():
        trigger = name in ("lt", "rt")
        info[code] = (0, 0, pad["trigger"]) if trigger else (middle, low, high)
    info[16] = info[17] = (0, -1, 1)
    say("register", name=pad["name"], vid=pad["vid"], pid=pad["pid"], bus="bluetooth",
        configuration=[{"type": UI_SET_EVBIT, "data": [EV_KEY, EV_ABS]},
                       {"type": UI_SET_KEYBIT, "data": sorted(pad["keys"].values())},
                       {"type": UI_SET_ABSBIT, "data": sorted(info)}],
        abs_info=[{"code": code, "info": {"value": value, "minimum": least, "maximum": most, "fuzz": 0, "flat": 0,
                                          "resolution": 0}} for code, (value, least, most) in sorted(info.items())])
    for step in sys.argv[2:]:
        name, equals, value = step.partition("=")
        if equals:
            part = float(value) / 100
            if name in ("lt", "rt"):
                put(EV_ABS, pad["axes"][name], round(part * pad["trigger"]))
            else:
                put(EV_ABS, pad["axes"][name], max(low, min(high, round(middle + part * (high - low) / 2))))
        elif step[-1] in "+-":
            button(step[:-1], step[-1] == "+")
        elif step in HAT or step in pad["keys"]:
            button(step, True)
            say("delay", duration=400)
            button(step, False)
            say("delay", duration=400)
        else:
            say("delay", duration=round(float(step) * 1000))
    return 0


if __name__ == "__main__":
    sys.exit(main())
