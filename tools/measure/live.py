"""What a compute shader has to remember, and where most: counted without a graphics card.

    slangc a.slang -target spirv ... -g1 -o a.spv       -g1: the results then name lines of the source
    python tools/measure/live.py a.spv cs_paths 366     entry point, and the features it is made for
    python tools/measure/live.py a.spv cs_paths 366 --what      also what it is that is remembered there
    python tools/measure/live.py a.spv cs_paths 366 --at-most 540       fails if it is more, for a test

A number that is worked out in one place and used in another has to be kept in between, in a
register. If there are not enough, the driver puts some aside in memory, before every ray and
after it. How many a shader needs is the most that it keeps at any one place, and that can be
counted: go through the program backwards, and note at each step what is still asked for.

The program is read as slangc writes it (SPIR-V). First it is made as small as a driver would
make it: what the features switch off is cut, variables become the values that were put into
them, and what nobody needs is dropped. `features` is the specialisation constant number 0.

What comes out is larger than what a driver needs, which also moves work around, calculates
things twice or reads them again. It is good for two things: finding the place, and
comparing two versions. The truth is vkplay --shader-stats, and the time.
"""
import argparse
import collections
import functools
import struct
from pathlib import Path

# The few of SPIR-V's instructions that need a word here; all others make new values out of old ones.
UNDEFINED, NAME, MEMBER_NAME, EXT_INST, ENTRY_POINT, STRING, LINE, NO_LINE = 1, 5, 6, 12, 15, 7, 8, 317
BOOL, INT, FLOAT, VECTOR, MATRIX, ARRAY, STRUCT, POINTER = 20, 21, 22, 23, 24, 28, 30, 32
TRUE, FALSE, CONSTANT, COMPOSITE, NULL, SPEC_TRUE, SPEC_FALSE, SPEC, SPEC_COMPOSITE, SPEC_OP = 41, 42, 43, 44, 46, 48, 49, 50, 51, 52
FUNCTION, FUNCTION_END, VARIABLE, LOAD, STORE, ACCESS, ACCESS_IN_BOUNDS, DECORATE, COPY, COPY_LOGICAL, BITCAST = 54, 56, 59, 61, 62, 65, 66, 71, 83, 400, 124
SHUFFLE, CONSTRUCT, EXTRACT, INSERT, PHI, LOOP_MERGE, MERGE, LABEL = 79, 80, 81, 82, 245, 246, 247, 248
JUMP, BRANCH, SWITCH, RAY_START, RAY_STEP = 249, 250, 251, 4473, 4477
NO_RESULT = {STORE, 63, 99, JUMP, BRANCH, SWITCH, 252, 253, 254, 255, 224, 225, 228, RAY_START, 4474, 4475, 4476}
# Those that work on each number of a vector for itself.
BY_NUMBER = {*range(109, 125), *range(126, 142), 142, *range(154, 192), *range(194, 206), 169}
EXT_BY_NUMBER = {*range(1, 33), *range(37, 54), 79, 80, 81}
WORD = 0xffffffff
FOLD = {166: lambda a, b: a or b, 167: lambda a, b: a and b, 168: lambda a: not a, 169: lambda a, b, c: b if a else c,
        164: lambda a, b: a == b, 165: lambda a, b: a != b, 170: lambda a, b: a == b, 171: lambda a, b: a != b,
        172: lambda a, b: a > b, 174: lambda a, b: a >= b, 176: lambda a, b: a < b, 178: lambda a, b: a <= b,
        128: lambda a, b: (a + b) & WORD, 130: lambda a, b: (a - b) & WORD, 132: lambda a, b: (a * b) & WORD,
        197: lambda a, b: a | b, 198: lambda a, b: a ^ b, 199: lambda a, b: a & b}


def text(words):
    return struct.pack(f"<{len(words)}I", *words).split(b"\0")[0].decode()


class Shader:
    """One entry point: its types, what is known beforehand, and its blocks of instructions."""

    def __init__(self, data, entry, features):
        words = struct.unpack(f"<{len(data) // 4}I", data)
        self.types, self.known, self.type_of, self.names, self.members = {}, {}, {}, {}, {}
        self.outside, self.variables, self.blocks, self.parts = set(), {}, {}, {}
        strings, start, features_id, inside, block, line, home = {}, None, None, False, None, "?", None
        at = 5
        while at < len(words):
            op, a = words[at] & 0xffff, words[at + 1:at + (words[at] >> 16)]
            at += words[at] >> 16
            if op == NAME: self.names[a[0]] = text(a[1:])
            elif op == MEMBER_NAME: self.members[a[0], a[1]] = text(a[2:])
            elif op == STRING: strings[a[0]] = Path(text(a[1:])).name
            elif op == ENTRY_POINT and text(a[2:]) == entry: start = a[1]
            elif op == DECORATE and a[1:] == (1, 0): features_id = a[0]     # SpecId 0
            elif op == FUNCTION: inside = a[1] == start
            elif op == FUNCTION_END: inside = False
            elif op == LINE:
                # Everything called is written out in place. So the line of the entry point's own
                # file that came last is the one from which this was called.
                here = f"{strings[a[0]]}:{a[1]}"
                if inside and home is None: home = a[0]
                if home is None or a[0] == home: line = called = here
                else: line = f"{here}, from {called}"
            elif inside:
                if op == LABEL: block = self.blocks.setdefault(a[0], [])
                elif op == VARIABLE: self.variables[a[1]] = self.types[a[0]][1]
                elif op not in (NO_LINE, LOOP_MERGE, MERGE): block.append((op, a, line))
            elif start is None or not self.blocks:
                self.declare(op, a, features if op == SPEC and a[1] == features_id else None)
        if not self.blocks:
            raise SystemExit(f"no entry point '{entry}'")
        self.cut()

    def declare(self, op, a, features):
        if op == BOOL: self.types[a[0]] = ("number", 0)       # one bit: not counted
        elif op in (INT, FLOAT): self.types[a[0]] = ("number", a[1] // 8)
        elif op in (VECTOR, MATRIX): self.types[a[0]] = ("list", a[1], a[2])
        elif op == ARRAY: self.types[a[0]] = ("list", a[1], self.known[a[2]])
        elif op == STRUCT: self.types[a[0]] = ("struct", a[1:])
        elif op == POINTER: self.types[a[0]] = ("pointer", a[2])
        elif 19 <= op <= 39 or op in (5341, 4472): self.types.setdefault(a[0], ("opaque",))
        elif op == VARIABLE: self.outside.add(a[1])
        elif op in (TRUE, SPEC_TRUE): self.known[a[1]] = True
        elif op in (FALSE, SPEC_FALSE): self.known[a[1]] = False
        elif op in (CONSTANT, SPEC): self.known[a[1]] = a[2] if features is None else features
        elif op in (COMPOSITE, SPEC_COMPOSITE): self.known[a[1]], self.parts[a[1]] = None, a[2:]
        elif op in (NULL, UNDEFINED): self.known[a[1]] = 0 if op == NULL else None
        elif op == SPEC_OP: self.known[a[1]] = FOLD[a[2]](*(self.known[x] for x in a[3:])) if a[2] in FOLD else None
        if op in (NULL, UNDEFINED) or CONSTANT <= op <= SPEC_OP: self.type_of[a[1]] = a[0]

    @functools.cache
    def numbers(self, kind):
        """A type taken apart: for each number in it the way to it and its size in bytes."""
        t = self.types[kind]
        if t[0] == "number": return [((), t[1])]
        if t[0] == "pointer": return [((), 8)]
        if t[0] == "opaque": return [((), 0)]
        parts = t[1] if t[0] == "struct" else [t[1]] * t[2]
        return [((i, *way), size) for i, part in enumerate(parts) for way, size in self.numbers(part)]

    @functools.cache
    def part(self, kind, way):
        """Which of these numbers belong to one part of it."""
        inside = [i for i, (w, _) in enumerate(self.numbers(kind)) if w[:len(way)] == tuple(way)]
        return slice(inside[0], inside[-1] + 1)

    def next(self, block):
        op, a, _ = self.blocks[block][-1]
        if op == JUMP: return [a[0]]
        value = self.known.get(a[0]) if op in (BRANCH, SWITCH) else None
        if op == BRANCH: return [a[1 if value else 2]] if value is not None else list(dict.fromkeys(a[1:3]))
        if op == SWITCH:
            ways = dict(zip(a[2::2], a[3::2]))
            return [ways.get(value, a[1])] if value is not None else list(dict.fromkeys([a[1], *ways.values()]))
        return []

    def cut(self):
        """Works out what is known beforehand and leaves out the blocks that nobody gets to, until nothing changes."""
        first, before = next(iter(self.blocks)), -1
        while before != len(self.known):
            before = len(self.known)
            self.order, open_, seen = [], [(first, iter(self.next(first)))], {first}
            while open_:                                # each block after all that lead to it, but for loops
                for b in open_[-1][1]:
                    if b not in seen:
                        seen.add(b)
                        open_.append((b, iter(self.next(b))))
                        break
                else: self.order.append(open_.pop()[0])
            self.order.reverse()
            self.previous = {b: [] for b in self.order}
            for b in self.order:
                for n in self.next(b): self.previous[n].append(b)
            for b in self.order:
                for op, a, _ in self.blocks[b]:
                    if op not in NO_RESULT and a[1] not in self.known: self.fold(b, op, a)

    def fold(self, block, op, a):
        if op == PHI:
            values = {(type(v), v) for v in (self.known.get(x) for x, p in zip(a[2::2], a[3::2]) if p in self.previous[block])}
            if len(values) == 1 and (value := values.pop()[1]) is not None: self.known[a[1]] = value
        elif op in FOLD:
            values = [self.known.get(x) for x in a[2:]]
            if op == 166 and True in values: self.known[a[1]] = True
            elif op == 167 and False in values: self.known[a[1]] = False
            elif None not in values: self.known[a[1]] = FOLD[op](*values)
        if a[1] in self.known: self.type_of[a[1]] = a[0]


# Numbers below 0 stand for constants, which cost nothing.
ANYTHING = -1       # somebody left it undefined


class Values:
    """The program with every variable replaced by what was put into it.

    A step is (the values it makes, the values it needs, does it do something that is seen outside, line, is it a ray)."""

    def __init__(self, shader):
        self.shader = shader
        self.size, self.needs, self.name, self.line = [], [], [], []
        self.steps = {b: [] for b in shader.order}
        self.constants = {}
        self.of = {}                # name in SPIR-V -> its values, one for each number
        self.chosen = {b: {} for b in shader.order}     # at its start: value -> {block before: the value it is for who comes from there}
        self.find_places()
        self.find_wanted()
        self.translate()
        self.join()

    def new(self, size, needs, name, line):
        self.size.append(size)
        self.needs.append([n for n in needs if n >= 0])
        self.name.append(name)
        self.line.append(line)
        return len(self.size) - 1

    def find_places(self):
        """Every number in every variable is a place of its own. Not so arrays with a calculated index: they lie in memory."""
        s, self.place, self.in_memory = self.shader, {v: (v, ()) for v in self.shader.variables}, set()
        for b in s.order:
            for op, a, _ in s.blocks[b]:
                if op in (ACCESS, ACCESS_IN_BOUNDS) and a[2] in self.place:
                    variable, way = self.place[a[2]]
                    index = [s.known.get(x) for x in a[3:]]
                    if None in index: self.in_memory.add(variable)
                    self.place[a[1]] = (variable, (*way, *(i for i in index if i is not None)))
                elif op == COPY and a[2] in self.place: self.place[a[1]] = self.place[a[2]]
        opaque = lambda t: s.types[t][0] == "opaque" or s.types[t][0] == "list" and opaque(s.types[t][1])
        self.rays = {v for v, t in s.variables.items() if opaque(t)}

    def places(self, pointer):
        """The places behind a pointer; None: in memory."""
        variable, way = self.place[pointer]
        if variable in self.in_memory or variable in self.rays: return None
        part = self.shader.part(self.shader.variables[variable], way)
        return [(variable, i) for i in range(part.start, part.stop)]

    def find_wanted(self):
        """For each block, the places that somebody reads later on, before something else is put there."""
        s, reads, writes = self.shader, {}, {}
        for b in s.order:
            reads[b], writes[b] = set(), set()
            for op, a, _ in s.blocks[b]:
                if op == LOAD and a[2] in self.place: reads[b] |= set(self.places(a[2]) or ()) - writes[b]
                elif op == STORE and a[0] in self.place: writes[b] |= set(self.places(a[0]) or ())
        self.wanted = backwards(s, reads, writes)[0]

    def get(self, x):
        """The values behind a name in SPIR-V, one for each number."""
        s = self.shader
        if x in self.of: return self.of[x]
        if x in s.parts: return [v for part in s.parts[x] for v in self.get(part)]
        known, kind = s.known.get(x), s.type_of.get(x)
        value = ANYTHING if known is None else self.constants.setdefault((type(known), known), -2 - len(self.constants))
        return [value] * (len(s.numbers(kind)) if kind else 1)

    def translate(self):
        s, at_end = self.shader, {}
        for b in s.order:
            before = s.previous[b]
            if len(before) == 1: now = dict(at_end[before[0]])
            else:
                now = {}
                for variable, i in sorted(self.wanted[b]) if before else ():
                    way, size = s.numbers(s.variables[variable])[i]
                    now[variable, i] = n = self.new(size, [], self.name_of(variable, way), s.blocks[b][0][2])
                    self.chosen[b][n] = {p: (at_end, p, (variable, i)) for p in before}
            for op, a, line in s.blocks[b]: self.instruction(b, op, a, line, now)
            at_end[b] = now
        for chosen in self.chosen.values():     # known only now: what each way brings
            for n, ways in chosen.items():
                for p, x in ways.items():
                    ways[p] = x[0][x[1]].get(x[2], ANYTHING) if len(x) == 3 else self.get(x[0])[x[1]]
                self.needs[n] = [v for v in ways.values() if v >= 0]

    def name_of(self, variable, way):
        s, kind, name = self.shader, self.shader.variables[variable], self.shader.names.get(variable, "")
        for i in way:
            t = s.types[kind]
            if t[0] == "struct": name, kind = f"{name}.{s.members.get((kind, i), i)}", t[1][i]
            elif s.types[t[1]][0] == "number": break
            else: name, kind = f"{name}[{i}]", t[1]
        return name

    def instruction(self, block, op, a, line, now):
        s, steps = self.shader, self.steps[block]
        if op == STORE and a[0] in self.place:
            places = self.places(a[0])
            if places is None: steps.append(([], [v for v in self.get(a[1]) if v >= 0], True, line, False))
            for p, value in zip(places or (), self.get(a[1])):
                now[p] = value
                if value >= 0 and not self.name[value]: self.name[value] = self.name_of(p[0], s.numbers(s.variables[p[0]])[p[1]][0])
            return
        if op in NO_RESULT:
            used = a[:1] if op in (BRANCH, SWITCH) else () if op == JUMP else a
            if op == BRANCH and a[0] in s.known: used = ()
            steps.append(([], [v for x in used for v in self.of.get(x, ()) if v >= 0], True, line, False))
            return
        kind, result = a[0], a[1]
        if result in s.known or op == UNDEFINED or result in self.place:
            s.type_of[result] = kind
            return
        s.type_of[result] = kind
        numbers = s.numbers(kind)
        # These only put numbers in another order.
        if op == LOAD and a[2] in self.place and (places := self.places(a[2])) is not None: moved = [now.get(p, ANYTHING) for p in places]
        elif op == LOAD and a[2] in self.place and self.place[a[2]][0] in self.rays: moved = [ANYTHING]
        elif op == CONSTRUCT: moved = [v for x in a[2:] for v in self.get(x)]
        elif op == EXTRACT: moved = self.get(a[2])[s.part(s.type_of[a[2]], a[3:])]
        elif op == SHUFFLE: moved = [(self.get(a[2]) + self.get(a[3]))[i] if i != WORD else ANYTHING for i in a[4:]]
        elif op == INSERT:
            moved = list(self.get(a[3]))
            moved[s.part(kind, a[4:])] = self.get(a[2])
        elif op in (COPY, COPY_LOGICAL, BITCAST) and len(self.get(a[2])) == len(numbers): moved = list(self.get(a[2]))
        else: moved = None
        if moved is not None:
            self.of[result] = moved
            return
        if op == PHI:
            self.of[result] = [self.new(size, [], s.names.get(result, ""), line) for _, size in numbers]
            for i, n in enumerate(self.of[result]):
                self.chosen[block][n] = {p: (x, i) for x, p in zip(a[2::2], a[3::2]) if p in s.previous[block]}
            return
        # A new value, made of others.
        operands = [self.of[x] for x in (a[4:] if op == EXT_INST else a[2:]) if x in self.of]
        by_number = op in BY_NUMBER or op == EXT_INST and a[3] in EXT_BY_NUMBER
        made = []
        for i, (_, size) in enumerate(numbers):
            needs = [o[i] if len(o) == len(numbers) else o[0] for o in operands] if by_number else [v for o in operands for v in o]
            made.append(self.new(size, needs, s.names.get(result, ""), line))
        self.of[result] = made
        if op == RAY_STEP: steps.append((made, [], True, line, True))
        elif by_number: steps += [([n], self.needs[n], False, line, False) for n in made]
        else: steps.append((made, self.needs[made[0]], False, line, False))

    def join(self):
        """Where every way brings the same value, there is nothing to choose, and it is that value."""
        self.same = list(range(len(self.size)))
        changed = True
        while changed:
            changed = False
            for n, ways in ((n, ways) for chosen in self.chosen.values() for n, ways in chosen.items()):
                if self.same[n] != n: continue
                brought = {self.find(v) for v in ways.values()} - {n, ANYTHING}
                if len(brought) > 1: continue
                self.same[n], changed = brought.pop() if brought else ANYTHING, True

    def find(self, n):
        while n >= 0 and self.same[n] != n: n = self.same[n]
        return n


def backwards(shader, reads, writes, along=lambda before, after: ()):
    """What is still needed at the start and at the end of each block. along: what is needed only by who goes from one to the other."""
    start, end = {b: set() for b in shader.order}, {}
    changed = True
    while changed:
        changed = False
        for b in reversed(shader.order):
            end[b] = {x for n in shader.next(b) for x in (*start[n], *along(b, n))}
            now = reads[b] | (end[b] - writes[b])
            if now != start[b]: start[b], changed = now, True
    return start, end


def count(shader):
    """For each ray what is remembered while it is under way, and the same for the place where it is most: [(line, values)], (line, values)."""
    while True:
        v = Values(shader)
        # What was put into a variable may turn out to be a constant, and to switch off more.
        constant = {number: value for (_, value), number in v.constants.items()}
        learned = {name: constant[v.find(values[0])] for name, values in v.of.items() if len(values) == 1 and v.find(values[0]) in constant}
        if not learned: break
        shader.known |= learned
        shader.cut()
    find, everywhere = v.find, [step for steps in v.steps.values() for step in steps]
    # What nobody needs is dropped: only what has an effect counts, and what that is made of.
    needed, open_ = set(), [n for made, needs, seen, _, ray in everywhere if seen for n in needs + (made if ray else [])]
    while open_:
        n = find(open_.pop())
        if n >= 0 and n not in needed:
            needed.add(n)
            open_ += v.needs[n]
    chosen = {b: {n: ways for n, ways in v.chosen[b].items() if n in needed and find(n) == n} for b in shader.order}
    steps, reads, writes = {}, {}, {}
    for b in shader.order:
        steps[b], reads[b], writes[b] = [], set(), set(chosen[b])
        for made, needs, seen, line, ray in v.steps[b]:
            made = {n for n in made if find(n) == n} & needed
            if not made and not seen: continue
            needs = {find(n) for n in needs if find(n) >= 0}
            steps[b].append((made, needs, line, ray))
            reads[b] |= needs - writes[b]
            writes[b] |= made
    # Who comes by one way needs only what is chosen on that way.
    end = backwards(shader, reads, writes, lambda before, b: {n for ways in chosen[b].values() if (n := find(ways[before])) >= 0})[1]
    rays, most = [], ("?", set())
    size = lambda values: sum(v.size[n] for n in values)
    for b in shader.order:
        alive, of_block = end[b], []
        for made, needs, line, ray in reversed(steps[b]):
            if ray: of_block.append((line, alive - made))
            if size(alive) > size(most[1]): most = (line, alive)
            alive = alive - made | needs
        rays += reversed(of_block)
    return v, rays, most, size


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("file", type=Path)
    parser.add_argument("entry")
    parser.add_argument("features", type=int, nargs="?", default=0)
    parser.add_argument("--what", action="store_true", help="also what is remembered at the place where it is most: bytes, name, line where it is made")
    parser.add_argument("--at-most", type=int, help="bytes; exit code 1 if more is remembered anywhere")
    args = parser.parse_args()
    v, rays, most, size = count(Shader(args.file.read_bytes(), args.entry, args.features))
    for i, (line, values) in enumerate(rays, 1): print(f"ray {i:2}: {size(values):4} bytes  {line}")
    print(f"most  : {size(most[1]):4} bytes  {most[0]}")
    if args.what:
        bytes_of = collections.Counter()
        for n in most[1]: bytes_of[v.line[n], v.name[n].split("[")[0].lstrip(".")] += v.size[n]
        for (line, name), number in bytes_of.most_common(): number and print(f"        {number:4} bytes  {line}  {name}")
    if args.at_most is not None and size(most[1]) > args.at_most:
        raise SystemExit(f"TOO MUCH: at most {args.at_most} bytes are allowed")


if __name__ == "__main__":
    main()
