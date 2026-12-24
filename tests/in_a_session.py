"""The realm in a session of its own, headless: boxed first, and then its native build goes on where that was.

    python tests/in_a_session.py <a WeaverOS whose session is built> <the build folder> [port]

WeaverOS's kit/checks/try_piece.py does it, twice: from new, with a hero sent and committed for a second and more; and
with what the old build kept in the session it comes from, a turn in which two heroes are committed so far (old/realm.held). Both
go through new code and a restart, after which a boxed realm has to play the turn again.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
weaveros, build = (os.path.abspath(p) for p in sys.argv[1:3])
port = sys.argv[3] if len(sys.argv) > 3 else "7834"


def tried(*how):
    return subprocess.run([sys.executable, "-B", os.path.join(weaveros, "kit", "checks", "try_piece.py"), "realm",
                           os.path.join(build, "pieces", "realm.wasm"), "--native", os.path.join(build, "Release", "realm.dll"),
                           "--port", port, *how]).returncode


# An act is an update long: C is held for 80 of them, and commitment rounds on to the next whole second.
commit = ["press:E", "right-click:640,200", "hold:C"] + ["move:%d,300" % (400 + i % 2) for i in range(80)] + ["release:C"]
failed = tried("--says", "Day 1, turn 1 of 9", "--says", "Bases broken: 0 of 3", *("--do=" + act for act in commit),
               "--then", "Committed to 2 of 24 s", "--then", "Vanguard, level 1", "--then", "2 s committed")
failed |= tried("--held", os.path.join(HERE, "old", "realm.held"), "--says", "Day 1, turn 4 of 9", "--says", "Committed to 8 of 24 s",
                "--says", "Shrine of the Oak: a choice waits", "--says", "Vanguard, level 1 (32 of 40 to the")
sys.exit(1 if failed else 0)
