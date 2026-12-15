"""Verify the observed survivors, their isometry classes and all one-row extensions."""

import itertools as it
import json
from collections import Counter
from hashlib import sha256
from math import factorial


def letters(n):
    return ["".join(u) for u in it.product("012", repeat=n)]


def dist(x, y):
    return sum(a != b for a, b in zip(x, y))


points = letters(7)
W = frozenset(
    x
    for x in points
    if x[4:] == "000" and x[:4].count("1") == 2 and x[:4].count("0") == 2
)
core = [
    "0000011",
    "0000102",
    "0000220",
    "0002121",
    "1111022",
    "1111110",
    "1111201",
    "2222000",
]
finish = {
    "A": "1112212 2220121 2221212",
    "B": "1121212 2212212 2220121",
    "C": "1112212 2220111 2221222",
    "D": "1112212 2220212 2221121",
}
codes = {k: frozenset(core + v.split()) for k, v in finish.items()}
H = factorial(7) * 6**7
X = [p for p in points if all(dist(p, t) <= 3 for t in W)]


def check(pred, msg):
    if not pred:
        raise ValueError(msg)


def transforms():
    # Every isometry preserving W can permute the varying and constant
    # positions separately. Binary complements in the varying positions
    # must all agree, since they preserve the middle layer.
    for top in it.permutations(range(4)):
        for end in it.permutations(range(4, 7)):
            for swap in ("012", "102"):
                for ways in it.product(("012", "021"), repeat=3):
                    letters_map = (swap,) * 4 + ways
                    yield top + end, letters_map


def apply(t, x):
    perm, lut = t
    return "".join(a[int(x[i])] for i, a in zip(perm, lut))


def before_after(c):
    uncovered = set()
    private = {x: set() for x in c}
    for y in points:
        hits = [x for x in c if dist(x, y) <= 3]
        if len(hits) == 1:
            private[hits[0]].add(y)
        if not hits:
            uncovered.add(y)
    check(uncovered == W, "hole set of eleven")
    return private


def ext_hist(private, x):
    # Removing an original center leaves its former private points
    # except those that are now covered by the added center.
    left = [sum(dist(y, x) > 3 for y in S) for S in private.values()]
    return sorted([6] + left)


def compact(L):
    return {str(k): v for k, v in sorted(Counter(L).items())}


def verify():
    check(len(W) == 6 and len(X) == 30, "repair count")
    check(
        X
        == [x for x in points if min(dist(x, a) for a in ("0000000", "1111000")) <= 1],
        "repair formula",
    )
    M = list(transforms())
    check(len(M) == len(set(M)) == 2304, "group enumeration")
    out = {}
    all_codes = set()
    for k, c in codes.items():
        check(len(c) == 11 and not c.intersection(X), "distinct")
        private = before_after(c)
        aut = []
        family = set()
        for t in M:
            check({apply(t, x) for x in W} == W, "preserve W")
            y = frozenset(apply(t, x) for x in c)
            family.add(y)
            if y == c:
                aut.append(t)
        check(not all_codes.intersection(family), "distinct near-cover classes")
        all_codes.update(family)
        check(len(aut) * len(family) == 2304, "orbit mass")
        orbits = []
        done = set()
        for x in X:
            if x in done:
                continue
            O = {apply(t, x) for t in aut}
            check(not O.intersection(done) and O.issubset(X), "repair orbits")
            done.update(O)
            hist = ext_hist(private, x)
            for y in O:
                check(ext_hist(private, y) == hist, "orbit invariance")
            check(min(hist) == 6, "minimum privacy")
            stab = len(aut) // len(O)
            check(stab * len(O) == len(aut), "repair stabilizer")
            orbits.append(
                {"first": x, "orbit": sorted(O), "stabilizer": stab, "privacy": hist}
            )
        check(done == set(X), "partition")
        out[k] = {
            "aut": len(aut),
            "fixed_holes": len(family),
            "classes": len(orbits),
            "orbits": orbits,
        }
    check(len(all_codes) == 512, "fixed holes count")
    serial = "\n".join(sorted(" ".join(sorted(c)) for c in all_codes)) + "\n"
    pairs = [o for d in out.values() for o in d["orbits"]]
    mass = sum(H // o["stabilizer"] for o in pairs)
    check(mass == 313528320 * 30, "labelled count")
    return {
        "repairs": X,
        "by_class": out,
        "fixed_count": len(all_codes),
        "fixed_sha": sha256(serial.encode()).hexdigest(),
        "distinct_marked": len(pairs),
        "marked_total": mass,
        "six_private": compact(o["privacy"].count(6) for o in pairs),
        "second": compact(o["privacy"][1] for o in pairs),
    }


def lookup():
    table = {}
    for label, code in codes.items():
        for t in transforms():
            image = tuple(sorted(apply(t, x) for x in code))
            if image in table:
                check(table[image] == label, "conflicting class")
            table[image] = label
    check(len(table) == 512, "enumeration for the common hole set")
    return table


def classify(rows, table):
    check(len(rows) == len(set(rows)) == 11, "repeated or missing center")
    check(all(x in universe for x in rows), "not a ternary word")
    missing = frozenset(q for q in points if all(dist(q, r) >= 4 for r in rows))
    check(len(missing) == 6, "wrong defect")
    cols = [sorted(set(c)) for c in zip(*missing)]
    varies = [i for i, c in enumerate(cols) if len(c) == 2]
    fixed = [i for i, c in enumerate(cols) if len(c) == 1]
    check(len(varies) == 4 and len(fixed) == 3, "unexpected hole shape")
    perm = varies + fixed
    # Any one transport suffices. The lookup table already contains
    # all images of the known classes under the stabilizer of W.
    for order in it.product((0, 1), repeat=4):
        maps = []
        for j, h in zip(perm, order + (0, 0, 0)):
            symbols = cols[j] + sorted(set("012").difference(cols[j]))
            maps.append(dict(zip(symbols, ("012", "102")[h])))

        def move(q, maps=maps):
            return "".join(t[q[i]] for i, t in zip(perm, maps))

        if frozenset(map(move, missing)) == W:
            value = tuple(sorted(map(move, rows)))
            check(value in table, "additional isometry class")
            return table[value]
    raise ValueError("hole set has a different orbit")


universe = frozenset(points)


def read_log(path):
    table = lookup()
    checked = False
    values = {}
    totals = Counter()
    graph = None
    block = []
    series = []
    for line in path.read_text(encoding="ascii").splitlines():
        words = line.split()
        check(bool(words), "empty data line")
        if words[0] == "controls":
            check(
                not checked and words[1:] == ["698880", "prices", "12", "restorations"],
                "control result",
            )
            checked = True
        elif words[0] == "found":
            check(words[1] == "6", "unexpected improvement")
            rows = tuple(words[2:])
            check(rows not in block, "duplicate output row")
            label = classify(rows, table)
            totals[label] += 1
            block.append(rows)
        elif words[0] == "summary":
            fields = list(map(int, words[1:]))
            check(len(fields) == 8, "expected eight counters")
            ell, d, tuples, partial, ready, viable, leaves, count = fields
            check(
                3 <= ell <= 7 and 0 <= d <= 5 and (ell, d) not in values,
                "duplicate or invalid branch",
            )
            check(
                0 <= count == len(block) <= leaves and 0 <= viable <= ready,
                "invalid counts",
            )
            check(min(tuples, partial) >= 0, "negative count")
            block = []
            values[ell, d] = fields
            series.append(fields)
        elif words[0] == "dense":
            check(
                graph is None and len(words) == 12 and words[10] == "min",
                "bad graph result",
            )
            graph = {
                "partitions": int(words[1]),
                "nodes": list(map(int, words[2:10])),
                "least": int(words[11]),
            }
            check(
                graph["partitions"] == 22935
                and graph["nodes"][-1] > 0
                and graph["least"] > 6,
                "graph branch",
            )
        else:
            raise ValueError("unknown search output")
    check(
        checked
        and graph is not None
        and set(values) == set(it.product(range(3, 8), range(6)))
        and not block,
        "incomplete traversal",
    )
    check(set(totals) == set(codes), "missing class")
    return {"dense": graph, "counts": series, "found": dict(sorted(totals.items()))}


def main():
    import argparse
    from pathlib import Path

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("transcript", type=Path)
    parser.add_argument("--expected", type=Path)
    parser.add_argument("--manifest", type=Path)
    args = parser.parse_args()
    if args.manifest:
        info = json.loads(args.manifest.read_bytes())
        check(
            sorted(core) == sorted(info["expected"]["canonical_core"]), "manifest core"
        )
        check(sorted(W) == sorted(info["expected"]["canonical_hole"]), "manifest holes")
        for s in codes:
            check(
                info["classes"][s]["canonical_tail"] == finish[s].split(),
                "manifest tails",
            )
    data = read_log(args.transcript)
    info = verify()
    check(
        info["six_private"] == {"1": 34} and min(map(int, info["second"])) == 29,
        "uniqueness",
    )
    data["extensions"] = {
        "labelled_codes": info["marked_total"],
        "isometry_classes": info["distinct_marked"],
        "single_six_count": info["six_private"]["1"],
        "second_private": info["second"],
        "by_class": {s: a["classes"] for s, a in info["by_class"].items()},
    }
    data["codes_with_normalized_holes"] = info["fixed_count"]
    data["normalized_sha256"] = info["fixed_sha"]
    data["automorphisms"] = {s: a["aut"] for s, a in info["by_class"].items()}
    data["labelled_eleven"] = sum(H // a["aut"] for a in info["by_class"].values())
    if args.expected:
        check(
            data == json.loads(args.expected.read_bytes()),
            "changed transcript or invariants",
        )
    print(json.dumps(data, sort_keys=True, indent=2))


if __name__ == "__main__":
    main()
