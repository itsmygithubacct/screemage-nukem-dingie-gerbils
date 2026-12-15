"""Exercise quit, keyboard interrupts and signals on a private terminal."""
import base64
import fcntl
import os
from pathlib import Path
import pty
import re
import select
import signal
import struct
import subprocess
import sys
import tempfile
import termios
import time

PACKET = re.compile(rb"\x1b_G([^;\x1b]*);([^\x1b]*)\x1b\\")
RESTORE = {
    "keyboard": rb"\x1b\[<\d*u",
    "mouse": rb"\x1b\[\?1003l",
    "pixel coordinates": rb"\x1b\[\?1016l",
    "mouse encoding": rb"\x1b\[\?1006l",
    "focus": rb"\x1b\[\?1004l",
    "alternate screen": rb"\x1b\[\?1049l",
}


def accept_frame(packet, pid, transport):
    keys = dict(pair.split(b"=", 1) for pair in packet[1].split(b",") if b"=" in pair)
    if keys.get(b"a") not in (b"T", b"t") or b"s" not in keys:
        return False
    if keys.get(b"t") == b"s":
        # Simulate the terminal consuming this process's shared frame.
        name = base64.b64decode(packet[2], validate=True).decode()
        if transport != "shm" or not re.fullmatch(rf"/kilix-fb-{pid}-\d+-\d+", name):
            raise RuntimeError(f"unexpected shared frame {name!r}")
        path = Path("/dev/shm") / name[1:]
        try:
            size = path.stat().st_size
            path.unlink()
        except FileNotFoundError:  # Game closed while we drained its final writes.
            return False
        if size != int(keys[b"s"]) * int(keys[b"v"]) * 4:
            raise RuntimeError("wrong shared frame size")
    elif transport != "inline":
        raise RuntimeError("unexpected inline frame")
    return True


IGNORED_KEYS = {
    "Ctrl+C": b"\x1b[99;5:1u\x1b[99;5:2u\x1b[99;5:3u",
    "ETX": b"\x03",
    "base-layout Ctrl+C": b"\x1b[1089::99;5:1u\x1b[1089::99;5:3u",
}


def exercise(binary, transport, action, home):
    master, slave = pty.openpty()
    try:
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 32, 104, 832, 512))
        original = termios.tcgetattr(slave)
        env = dict(os.environ, HOME=str(home), XDG_DATA_HOME=str(home / "share"),
                   TERM="xterm-kitty", KITTYFB_TRANSPORT=transport, KITTYFB_SKIP_PROBE="1",
                   SCREEMAGE_MUTE="1")
        with subprocess.Popen([binary, "--renderer=scalar"], env=env, stdin=slave,
                              stdout=slave, stderr=slave, start_new_session=True) as game:
            pending = b""
            frames = 0
            sent = False
            deadline = time.monotonic() + 20
            try:
                while True:
                    if time.monotonic() > deadline:
                        raise RuntimeError(f"{transport} {action} timed out after {frames} frames")
                    if not select.select([master], [], [], 0.05)[0]:
                        if game.poll() is not None and not select.select([master], [], [], 0)[0]:
                            break
                        continue
                    pending += os.read(master, 65536)
                    while packet := PACKET.search(pending):
                        pending = pending[packet.end():]
                        if not accept_frame(packet, game.pid, transport):
                            continue
                        frames += 1
                        if frames == 1:
                            # Keep drawing until we explicitly request and confirm a quit.
                            os.write(master, b"c\x1b[99;5:3u" + IGNORED_KEYS.get(action, b"") * 2)
                        if frames == 4 and not action.startswith("SIG"):
                            os.write(master, b"q")
                        if frames == 7:
                            if action.startswith("SIG"):
                                game.send_signal(getattr(signal, action))
                            else:
                                os.write(master, b"q")
                            sent = True
            finally:
                if game.poll() is None:
                    game.kill()
            if not sent or game.returncode:
                raise RuntimeError(f"{transport} {action} exit={game.returncode} frames={frames} "
                                   f"tail={pending[-180:]!r}")
        if original != termios.tcgetattr(slave):
            raise RuntimeError(f"{action} left the terminal in raw mode")
        # A quit can interrupt a chunk. A string terminator must precede
        # the mode resets. Ignore image deletes during final cleanup.
        pending = re.sub(rb"\x1b_Ga=d[^\x1b]*\x1b\\", b"", pending)
        if b"\x1b_G" in pending:
            end = pending.find(b"\x1b\\", pending.rfind(b"\x1b_G"))
            if end < 0:
                raise RuntimeError(f"{action} left the last graphics command open")
            pending = pending[end + 2:]
        for mode, pattern in RESTORE.items():
            if not re.search(pattern, pending):
                raise RuntimeError(f"{action} did not restore {mode}: {pending[-200:]!r}")
        if not (home / "data/screemage-nukem-dingie-gerbils/settings.kxps").is_file():
            raise RuntimeError(f"{action} did not save settings through the linked data home")
        print(f"PASS {transport} terminal restore and settings save after {action}")
    finally:
        os.close(master)
        os.close(slave)


if __name__ == "__main__":
    for transport in ("inline", "shm"):
        for action in ("Q", *IGNORED_KEYS, "SIGINT", "SIGTERM"):
            with tempfile.TemporaryDirectory() as directory:
                home = Path(directory)
                (home / "data").mkdir(mode=0o700)
                (home / "share").symlink_to(home / "data")
                exercise(Path(sys.argv[1]).resolve(), transport, action, home)
