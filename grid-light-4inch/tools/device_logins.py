"""Puts the logins into the board's own memory over USB. Needed once, and again after
a login changes or the whole flash is erased. Updates over Wi-Fi do not touch them.

  C:\\pio\\penv\\Scripts\\python.exe tools\\device_logins.py [show] [--test]

Deye and address: device_logins.json. Salus: salus_config.json. "show" only lists what
is set. --test is for the "screentest" build. Values are never printed."""
import os, sys, time
import serial
from private_values import device_logins

s = serial.Serial()
s.port, s.baudrate, s.timeout = os.environ.get("BOARD_PORT", "COM11"), 230400 if "--test" in sys.argv else 115200, 0.3
s.dtr = s.rts = False
s.open()


def send(*lines):
    s.reset_input_buffer()
    s.write("".join(l + "\n" for l in lines).encode())
    until, answer = time.time() + 6, []
    while time.time() < until:
        line = s.readline().decode("latin1").strip()
        if line in ("OK", "FAILED"):
            return line == "OK", answer
        if line.startswith("login "):
            answer.append(line)
    return False, answer


if "show" not in sys.argv:
    for key, value in device_logins().items():
        ok = any(send("login", key, value)[0] for _ in range(3))
        print(key, "sent" if ok else "FAILED")
        if not ok:
            sys.exit("Is the board connected and running? Close other serial monitors.")
ok, answer = send("logins")
print("\n".join(answer) if ok else "No answer from the board")
sys.exit(not ok)
