#!/usr/bin/env python3
"""Screenshots of every app on the real screen and on the disk of the board.

It uses `run <app> &` (the console stays in the shell and the app on the screen) and `!!exit` to close it, and it
opens the port with `os.open` and termios so that no modem line moves and the board does not
reiniciï.

  python3 tools/shots.py --port /dev/ttyACM1
  python3 tools/shots.py --port /dev/ttyACM1 --only weather,agenda
"""
import argparse
import os
import select
import sys
import termios
import time

PORT = "/dev/ttyACM1"
OUT = "/sd/shots"

# **The views of every app**: (app, [(label, argument)]). An app that takes no argument has only one, and the ones that
# take one are started again with the path that opens another page (docs/30, docs/40).
VIEWS = [
    # **The pages that one start can open** (docs/30, docs/40): an app with no arguments has one, and the ones that take them are
    # started again with the path that opens another view. The ones that eat the board or the data —`wipe` erases the flash and
    # `device_lock` tapa el vidre— no es demanen.
    ("home_eink", [("1", "")]),
    ("about", [("1", "")]),
    ("weather", [("1", "")]),
    ("meteo", [("1", "")]),
    ("agenda", [("1", "")]),
    ("clock", [("1", "")]),
    ("stats", [("1", "")]),
    ("battery", [("1", "")]),
    ("energy", [("1", "")]),
    ("files", [("1", ""), ("2", "/sd/shots")]),
    ("editor", [("1", "")]),
    ("fonts", [("1", ""), ("2", "shelf")]),
    ("appinfo", [("1", "")]),
    ("settings", [("1", "")]),
    ("timeclock", [("1", ""), ("2", "week"), ("3", "keys")]),
    ("tz", [("1", ""), ("2", "zones")]),
    ("jellyfin", [("1", "")]),
    ("reader", [("1", "")]),
    ("images", [("1", "")]),
    ("handwrite", [("1", "")]),
    ("paint", [("1", "")]),
    ("gps", [("1", "")]),
    ("lora", [("1", "")]),
    ("bthid", [("1", "")]),
    ("btkbd", [("1", "")]),
    ("gradient", [("1", "")]),
    ("luaperf", [("1", "")]),
    ("splash", [("1", "")]),
    ("shell", [("1", "")]),
    ("banner", [("1", "")]),
    ("life", [("1", "")]),
    ("tetris", [("1", "")]),
    ("snake", [("1", "")]),
    ("minesweeper", [("1", "")]),
    ("2048", [("1", "")]),
    ("calculator", [("1", "")]),
    ("moonlight", [("1", "")]),
]


class Board:
    def __init__(self, port):
        self.fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        attrs = termios.tcgetattr(self.fd)
        attrs[0] = 0
        attrs[1] = 0
        attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        attrs[3] = 0
        attrs[4] = attrs[5] = termios.B115200
        attrs[2] &= ~termios.HUPCL
        termios.tcsetattr(self.fd, termios.TCSANOW, attrs)
        termios.tcflush(self.fd, termios.TCIOFLUSH)

    def close(self):
        try:
            os.close(self.fd)
        except OSError:
            pass

    def write(self, text):
        os.write(self.fd, text.encode("latin-1"))

    def read_for(self, seconds, quiet_after=None):
        got = b""
        end = time.time() + seconds
        last = time.time()
        while time.time() < end:
            ready, _, _ = select.select([self.fd], [], [], 0.1)
            if ready:
                try:
                    chunk = os.read(self.fd, 8192)
                except BlockingIOError:
                    continue
                if chunk:
                    got += chunk
                    last = time.time()
            elif quiet_after is not None and got and (time.time() - last) >= quiet_after:
                break
        return got.decode("latin-1", "replace")

    def command(self, line, seconds=20.0, quiet=1.0):
        self.write(line + "\r\n")
        return self.read_for(seconds, quiet_after=quiet)

    @staticmethod
    def clean(text):
        return [one.strip() for one in text.splitlines()
                if one.strip() and not one.strip().endswith("lunok>")]


def take(board, app, label, where, settle, out):
    print("  %-12s %s" % (app, where or "(primer)"))
    sys.stdout.flush()
    start = ("run %s %s &" % (app, where)) if where else ("run %s &" % app)
    board.command(start, seconds=30)
    time.sleep(settle)
    answer = board.clean(board.command("screenshot %s/%s/%s.png" % (out, app, label), seconds=90, quiet=8.0))
    said = [one for one in answer if one.startswith("screenshot")]
    for one in (said or answer)[-1:]:
        print("      " + one)
    if not said:
        ok = False
    else:
        ok = True
    return ok
    board.command("!!exit", seconds=10)
    time.sleep(1.2)
    board.command("home", seconds=10)
    time.sleep(0.8)


def main(argv):
    parser = argparse.ArgumentParser(description="Les captures de cada app, al disc de la placa.")
    parser.add_argument("--port", default=PORT)
    parser.add_argument("--out", default=OUT)
    parser.add_argument("--settle", type=float, default=8.0)
    parser.add_argument("--only", default="")
    parser.add_argument("--list", action="store_true")
    args = parser.parse_args(argv)

    if args.list:
        for app, views in VIEWS:
            print("%-12s %d" % (app, len(views)))
        return 0

    wanted = set(one.strip() for one in args.only.split(",") if one.strip())
    try:
        board = Board(args.port)
    except OSError as why:
        print("el port %s no s'ha pogut obrir: %s" % (args.port, why))
        return 1
    made = 0
    try:
        board.write("\r\n")
        board.read_for(1.5, quiet_after=0.5)
        said = board.clean(board.command("version"))
        if said:
            print(said[0])
        for app, views in VIEWS:
            if wanted and app not in wanted:
                continue
            board.command("mkdir %s/%s" % (args.out, app), seconds=10)
            for label, where in views:
                if take(board, app, label, where, args.settle, args.out):
                    made += 1
    finally:
        board.close()
    print("\n%d captura(es) demanades a %s" % (made, args.out))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
