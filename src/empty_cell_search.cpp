// Exhaust the 11-row ternary covering problem of length seven and radius three.
// C++20, no solver, no input files, one CPU. Compile with -O3.
// See docs/EMPTY_CELL_SEARCH.md for the two exhaustive cases.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using Word = int;
using Mask = unsigned;
using Count = std::uint64_t;
using std::array;
using std::cout;
using std::vector;

constexpr int rows = 11, width = 7, suffix = 5;
constexpr int space = 2187, tail = 243;
constexpr int big = 7, small = rows - big;

void require(bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}

int distance(int x, int y) {
    int d = 0;
    while (x || y) {
        d += x % 3 != y % 3;
        x /= 3;
        y /= 3;
    }
    return d;
}

// A separate direct test, also used for the positive control.
int holes(const vector<Word>& code) {
    int missed = 0;
    for (Word w = 0; w < space; ++w) {
        bool covered = false;
        for (Word v : code) {
            if (distance(v, w) <= 3) {
                covered = true;
                break;
            }
        }
        missed += !covered;
    }
    return missed;
}

[[noreturn]] void witness(const vector<Word>& code) {
    cout << "Candidate with " << code.size() << " rows, base ten";
    for (Word w : code) cout << ' ' << w;
    cout << '\n';
    throw std::runtime_error("found a covering");
}

// The 243-bit universe is stored in four limbs. No bit at index >= 243 is set.
struct Set {
    array<std::uint64_t, 4> a{};
    void put(int i) { a[i/64] |= std::uint64_t{1} << (i%64); }
    bool empty() const { return !(a[0] | a[1] | a[2] | a[3]); }
    int first() const {
        for (int i = 0; i < 4; ++i)
            if (a[i]) return 64*i + std::countr_zero(a[i]);
        return -1;
    }
    int count() const {
        return std::popcount(a[0]) + std::popcount(a[1])
             + std::popcount(a[2]) + std::popcount(a[3]);
    }
    Set minus(const Set& b) const {
        Set r;
        for (int i = 0; i < 4; ++i) r.a[i] = a[i] & ~b.a[i];
        return r;
    }
    Set intersect(const Set& b) const {
        Set r;
        for (int i = 0; i < 4; ++i) r.a[i] = a[i] & b.a[i];
        return r;
    }
};

struct Cube {
    Set all;
    array<Set, tail> b1{}, b2{}, greater_equal{};
    array<array<Set, tail>, 6> far{};
    array<array<int, 11>, tail> near{};
    std::uint8_t dist[tail][tail]{};
    Mask zeros[tail]{}, twos[tail]{}, ties[tail]{}, reversed[tail]{};
    Set legal[32][16]{};

    Cube() {
        for (int i = 0; i < tail; ++i) {
            all.put(i);
            for (int j = 0; j < tail; ++j) {
                int d = distance(i, j);
                dist[i][j] = static_cast<std::uint8_t>(d);
                if (d <= 1) b1[i].put(j);
                if (d <= 2) b2[i].put(j);
                if (j >= i) greater_equal[i].put(j);
                for (int h = 0; h <= d; ++h) far[h][i].put(j);
            }
            require(b1[i].count() == 11 && b2[i].count() == 51, "ball volume");
            int index = 0;
            for (int j = 0; j < tail; ++j)
                if (dist[i][j] <= 1) near[i][index++] = j;
            // Digit zero is the least significant ternary digit.
            int q = i;
            for (int j = 0; j < suffix; ++j, q /= 3) {
                int a = q % 3, b = (q/3) % 3;
                if (a == 0) zeros[i] |= 1u << j;
                if (a == 2) twos[i] |= 1u << j;
                if (j+1 == suffix) continue;
                if (a == b) ties[i] |= 1u << j;
                if (a < b) reversed[i] |= 1u << j;
            }
            for (int z = 0; z < 32; ++z)
                for (int t = 0; t < 16; ++t)
                    if (!(twos[i] & z) && !(reversed[i] & t)) legal[z][t].put(i);
        }
    }
};

const Cube cube;

struct Test {
    Mask two, three;
};

struct Counts {
    Count tuples = 0;
    array<Count, small+1> complete{};
    Count tails = 0, supports = 0, axes = 0, squares = 0;
};

// A prefix symbol occurs on a set of row indices. The first two symbols
// used for the light empty cell have disjoint supports A and B.
// For the rest of a column we try every two-coloring, up to color swap.
bool colors(const vector<Test>& tests, Mask fixed, Mask free_set, vector<Mask>& result) {
    result.clear();
    array<Mask, tail> split;
    int n = 0;
    for (auto [two, three] : tests) {
        if (two & fixed) continue;
        Mask m = free_set & (two | (three & fixed));
        if (std::popcount(m) < 2) return false;
        split[n++] = m;
    }
    // Include the all-one and empty colorings up to exchange.
    for (Mask x = free_set;; x = (x-1) & free_set) {
        if (x < (free_set ^ x)) break;
        bool ok = true;
        for (int j = 0; j < n; ++j) {
            if (!(x & split[j]) || !((free_set ^ x) & split[j])) {
                ok = false;
                break;
            }
        }
        if (ok) result.push_back(x);
        if (!x) break;
    }
    return !result.empty();
}

// Recover the first two columns and check each possible lift against all
// 2187 words. The few columns that pass the necessary tests are cheap.
template<int R, int B>
bool lift(const array<Word,R>& code, Counts& counts, bool control = false) {
    static_assert(0 < B && B < R && R <= 16);
    ++counts.tails;
    constexpr Mask universe = (1u << R)-1, nominal = (1u << B)-1;
    vector<Test> tests;
    tests.reserve(tail);
    Mask forced = 0;
    for (Word w = 0; w < tail; ++w) {
        Mask two = 0, three = 0;
        bool automatic = false;
        for (int i = 0; i < R; ++i) {
            int d = cube.dist[w][code[i]];
            if (d < 2) {
                automatic = true;
                break;
            }
            if (d == 2) two |= 1u << i;
            if (d == 3) three |= 1u << i;
        }
        if (automatic) continue;
        Mask options = nominal & two;
        require(options != 0, "nominal tail does not cover the empty cell");
        if (std::has_single_bit(options)) forced |= options;
        tests.push_back({two, three});
    }

    vector<Mask> xs, ys;
    // Demote any subset of nominal large balls. Thus the true total
    // size of the two disjoint supports may be anything from zero to B.
    Mask optional = nominal ^ forced;
    for (Mask add = optional;; add = (add-1) & optional) {
        Mask active = forced | add;
        if (std::all_of(tests.begin(), tests.end(),
                        [=](Test t) { return t.two & active; })) {
            ++counts.supports;
            for (Mask a = active;; a = (a-1) & active) {
                Mask b = active ^ a;
                if (a < b) break; // exchange the two columns
                if (colors(tests, a, universe ^ b, ys) &&
                    colors(tests, b, universe ^ a, xs)) {
                    ++counts.axes;
                    for (Mask x : xs) for (Mask y : ys) {
                        ++counts.squares;
                        vector<Word> full(R);
                        for (int i = 0; i < R; ++i) {
                            Mask bit = 1u << i;
                            int u = (a & bit) ? 0 : ((x & bit) ? 1 : 2);
                            int v = (b & bit) ? 0 : ((y & bit) ? 1 : 2);
                            full[i] = code[i] + tail*(u + 3*v);
                        }
                        if (holes(full) == 0) {
                            if (control) return true;
                            witness(full);
                        }
                    }
                }
                if (!a) break;
            }
        }
        if (!add) break;
    }
    return false;
}

class EmptyCell {
    array<Word, rows> code{};
    Counts stats;
    int minimum = 0;

    // Unused centers are unrestricted. Order among these last positions
    // is immaterial because lift() assigns every row its own prefix.
    void fill(int depth, int start) {
        if (!depth) {
            lift<rows,big>(code, stats);
            return;
        }
        for (Word w = start; w < tail; ++w) {
            code[rows-depth] = w;
            fill(depth-1, w);
        }
    }

    void finish(Set missing, int depth) {
        if (missing.empty()) {
            ++stats.complete[depth];
            fill(depth, 0);
            return;
        }
        if (!depth || missing.count() > 11*depth) return;

        // A radius-one ball contains at most one member of a set whose
        // pairwise distances are >= 3. Greedily find such a set.
        Set pack = missing;
        for (int i = 0; i < depth && !pack.empty(); ++i)
            pack = pack.minus(cube.b2[pack.first()]);
        if (!pack.empty()) return;

        int z = missing.first();
        for (Word w : cube.near[z]) {
            code[rows-depth] = w;
            finish(missing.minus(cube.b1[w]), depth-1);
        }
    }

    // The first two entries are a closest pair. Other entries occur in
    // nondecreasing numeric order. The zero and tie masks fix only the
    // coordinates still interchangeable after the preceding entries.
    void extend(int n, Set missing, Set possible, Mask zero, Mask tie) {
        Set next = possible.intersect(cube.legal[zero][tie]);
        while (!next.empty()) {
            Word w = next.first();
            next.a[w/64] &= next.a[w/64]-1;
            code[n] = w;
            Set rest = missing.minus(cube.b2[w]);
            if (n+1 == big) {
                ++stats.tuples;
                finish(rest, small);
            } else {
                auto valid = possible.intersect(cube.greater_equal[w]).intersect(cube.far[minimum][w]);
                extend(n+1, rest, valid, zero & cube.zeros[w], tie & cube.ties[w]);
            }
        }
    }

public:
    Counts run(int d) {
        stats = {};
        minimum = d;
        Word y = 0;
        for (int j = 0; j < d; ++j) y = 3*y + 1;
        code[0] = 0;
        code[1] = y;
        // d = 0 is intentional. Two nominal centers may coincide.
        Set possible = cube.greater_equal[y].intersect(cube.far[d][0]).intersect(cube.far[d][y]);
        extend(2, cube.all.minus(cube.b2[0]).minus(cube.b2[y]),
               possible, cube.zeros[y], cube.ties[y]);
        return stats;
    }
};

void check_empty() {
    EmptyCell search;
    cout << "d tuples full-0 full-1 full-2 full-3 full-4 tails active axes squares\n";
    for (int d = 0; d <= 5; ++d) {
        Counts a = search.run(d);
        cout << d << ' ' << a.tuples;
        for (auto n : a.complete) cout << ' ' << n;
        cout << ' ' << a.tails << ' ' << a.supports << ' ' << a.axes << ' ' << a.squares << '\n';
        cout.flush();
    }
}

// The complementary branch. Each column is a partition of the eleven
// labelled rows into three parts. Distinct parts of the same size are
// ordered by their masks so the names of the three symbols disappear.
struct Partition {
    array<Mask, 3> bins;
    array<int, 3> sizes;
};

bool adjacent(const Partition& a, const Partition& b) {
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            if (a.sizes[i] + b.sizes[j] <= big && !(a.bins[i] & b.bins[j]))
                return false;
    return true;
}

class NoLightCell {
    vector<Partition> parts;
    array<int, 2> first{};
    array<int, width> chosen{};
    array<Count, width+1> nodes{};
    array<Count, space+1> hist{};

    void append(int t, int a, int b, int c) {
        first[t] = static_cast<int>(parts.size());
        constexpr Mask all = (1u << rows)-1;
        for (Mask x = 1; x < all; ++x) if (std::popcount(x) == a) {
            Mask rest = all ^ x;
            for (Mask y = rest; y; y = (y-1) & rest) {
                if (std::popcount(y) != b) continue;
                Mask z = rest ^ y;
                if ((a == b && x >= y) || (b == c && y >= z)) continue;
                parts.push_back({{x, y, z}, {a, b, c}});
            }
        }
    }

    void check() {
        vector<Word> code(rows, 0);
        for (int j : chosen) {
            auto p = parts[j].bins;
            for (int i = 0; i < rows; ++i) {
                Mask r = 1u << i;
                code[i] = 3*code[i] + ((p[0] & r) ? 0 : ((p[1] & r) ? 1 : 2));
            }
        }
        int h = holes(code);
        if (!h) witness(code);
        ++hist[h];
    }

    // Kept in increasing index order. At each depth consider every
    // possible next column and intersect its neighborhood with the rest.
    void extend(int n, const vector<int>& pool) {
        ++nodes[n];
        if (n == width) {
            check();
            return;
        }
        if (static_cast<int>(pool.size()) < width-n) return;
        vector<int> next;
        for (int i = 0; i <= static_cast<int>(pool.size())-(width-n); ++i) {
            chosen[n] = pool[i];
            next.clear();
            for (int j = i+1; j < static_cast<int>(pool.size()); ++j)
                if (adjacent(parts[pool[i]], parts[pool[j]])) next.push_back(pool[j]);
            extend(n+1, next);
        }
    }

public:
    void run(int least) {
        if (least == 2) {
            append(0, 2, 2, 7);
            append(1, 2, 3, 6);
        } else {
            append(0, 3, 3, 5);
            append(1, 3, 4, 4);
        }
        for (int i = 0; i < static_cast<int>(parts.size()); ++i)
            require(!adjacent(parts[i], parts[i]), "a partition could repeat");
        // The first partition of the smallest type in a clique can be
        // fixed by permuting rows. The other six columns remain unrestricted.
        for (int type : {0, 1}) {
            chosen[0] = first[type];
            vector<int> pool;
            for (int i = first[type]+1; i < static_cast<int>(parts.size()); ++i)
                if (adjacent(parts[chosen[0]], parts[i])) pool.push_back(i);
            extend(1, pool);
        }
        cout << "least " << least << " partitions " << parts.size()
             << " seven-cliques " << nodes[width] << '\n';
        cout << "holes:frequency";
        for (int h = 0; h <= space; ++h)
            if (hist[h]) cout << ' ' << h << ':' << hist[h];
        cout << '\n';
    }
};

// The positive control is data/baseline_code_12.txt. For each omitted
// two-symbol pattern, erase its columns, then recover a cover from just
// the tails. Check all three possible sizes of the union of the supports.
void self_test() {
    const array<std::string, 12> known{
        "0000000", "0001012", "0002021", "0022010", "0212211", "1102110",
        "1121101", "1210222", "2000011", "2120122", "2211220", "2212202"
    };
    vector<Word> code;
    for (const auto& s : known) code.push_back(std::stoi(s, nullptr, 3));
    require(holes(code) == 0, "baseline is not a cover");
    for (int i = 0; i < 12; ++i) {
        vector<Word> reduced = code;
        reduced.erase(reduced.begin()+i);
        require(holes(reduced) > 0, "negative control unexpectedly covered");
    }

    array<int, 3> tested{};
    for (int i = 0; i < width; ++i) for (int j = i+1; j < width; ++j) {
        for (char x : {'0', '1', '2'}) for (char y : {'0', '1', '2'}) {
            if (std::any_of(known.begin(), known.end(),
                    [=](const auto& s){ return s[i] == x && s[j] == y; }))
                continue;
            int n = 0;
            array<Word, 12> tails{};
            for (bool large : {true, false}) {
                for (const auto& s : known) {
                    if ((s[i] == x || s[j] == y) != large) continue;
                    Word w = 0;
                    for (int h = 0; h < width; ++h)
                        if (h != i && h != j) w = 3*w + (s[h]-'0');
                    tails[n++] = w;
                }
                if (large) {
                    require(7 <= n && n <= 9, "unexpected support size");
                    ++tested[n-7];
                }
            }
            Counts counts;
            require(lift<12, 9>(tails, counts, true), "positive lift failed");
        }
    }
    require(tested == array<int, 3>{6, 6, 6}, "baseline empty cells");
    cout << "controls: 2187 words covered, 12 deletions rejected, 18 lifts recovered\n";
}

} // namespace

int main(int argc, char** argv) {
    try {
        std::string mode = argc == 1 ? "--all" : argv[1];
        require(argc <= 2 && (mode == "--self-test-only" || mode == "--empty" ||
                mode == "--graph" || mode == "--all"),
                "usage: empty-cell-search [--self-test-only|--empty|--graph|--all]");
        self_test();
        if (mode == "--all" || mode == "--graph") {
            NoLightCell{}.run(2);
            NoLightCell{}.run(3);
        }
        if (mode == "--all" || mode == "--empty") check_empty();
        if (mode == "--all") cout << "PASS: no 11-row cover, 12-row cover verified\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
