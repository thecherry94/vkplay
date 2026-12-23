"""Does live.py count what a small shader remembers, as one counts it by hand?

    test_live.py <slangc>       all checks, then all of them again with mistakes made on purpose
"""
import subprocess
import sys
import tempfile
from pathlib import Path

import live

HERE = Path(__file__).parent


def counted(program, entry, features=0):
    _, rays, most, size = live.count(live.Shader(program, entry, features))
    return [size(values) for _, values in rays], size(most[1]), most[0]


def line_of(code):
    lines = (HERE / "live_test.slang").read_text().splitlines()
    return f"live_test.slang:{next(i for i, line in enumerate(lines, 1) if code in line)}"


# What is alive is said in live_test.slang, line by line.
CHECKS = {
    "one value is kept during a ray": lambda p: counted(p, "cs_keeps")[0] == [16],
    "a feature brings a second": lambda p: counted(p, "cs_keeps", 1)[0] == [32],
    "a copy costs nothing": lambda p: counted(p, "cs_keeps", 2)[0] == [16],
    "a switch handed on in a variable": lambda p: counted(p, "cs_handed_on", 1)[0] == [16] and counted(p, "cs_handed_on")[0] == [4],
    "each ray for itself": lambda p: counted(p, "cs_two")[0] == [16, 4],
    "the most is between the two": lambda p: counted(p, "cs_two")[1:] == (80, line_of("d = data[8]")),
    "a loop needs it again": lambda p: counted(p, "cs_loop")[0] == [32],
}


def checks(program):
    wrong = []
    for name, check in CHECKS.items():
        try: good = check(program)
        except Exception as problem: good, name = False, f"{name} ({type(problem).__name__})"
        if not good: wrong.append(name)
    return wrong


def both_ways(op, a, line):
    return list(a[:1] if op == live.JUMP else a[1:3] if op == live.BRANCH else ())


MISTAKES = {
    282: ("what the features switch off stays", live.Shader, "next", lambda self, block: both_ways(*self.blocks[block][-1])),
    283: ("a copy counts like the original", live.Values, "join", lambda self: setattr(self, "same", list(range(len(self.size))))),
    284: ("nobody goes round a loop twice", live, "backwards", None),
}


def once(shader, reads, writes, along=lambda before, after: ()):
    """As live.backwards, but it looks at each block only once."""
    start, end = {b: set() for b in shader.order}, {}
    for b in reversed(shader.order):
        end[b] = {x for n in shader.next(b) for x in (*start[n], *along(b, n))}
        start[b] = reads[b] | (end[b] - writes[b])
    return start, end


def main():
    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder) / "live_test.spv"
        done = subprocess.run([sys.argv[1], HERE / "live_test.slang", "-target", "spirv", "-profile", "spirv_1_6", "-fvk-use-entrypoint-name",
                               "-g1", "-o", file], capture_output=True, text=True)
        if done.returncode:
            sys.exit(done.stdout + done.stderr)
        program = file.read_bytes()
    for entry, features in (("cs_keeps", 0), ("cs_keeps", 1), ("cs_keeps", 2), ("cs_handed_on", 0), ("cs_handed_on", 1), ("cs_two", 0), ("cs_loop", 0)):
        print(f"{entry} {features}: rays {counted(program, entry, features)[0]}, most {counted(program, entry, features)[1:]}")
    wrong = checks(program)
    for number, (what, place, name, instead) in MISTAKES.items():
        right = getattr(place, name)
        setattr(place, name, instead or once)
        found = checks(program)
        setattr(place, name, right)
        print(f"mistake {number}, {what}: {'found by: ' + ', '.join(found) if found else 'NOT NOTICED'}")
        if not found: wrong.append(f"mistake {number}")
    sys.exit(f"WRONG: {', '.join(wrong)}" if wrong else 0)


if __name__ == "__main__":
    main()
