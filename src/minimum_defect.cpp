// How many words can eleven ternary radius-three balls miss in length seven?
// Closest-pair normalization, disjoint completion and exact nine-point costs.
// The cube data and pair normalization are shared with empty_cell_search.cpp.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <set>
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

void require(bool ok, const char* reason) {
    if (!ok) {
        throw std::runtime_error(reason);
    }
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

// The 243-bit universe is stored in four limbs. No bit at index >= 243 is set.
struct Set {
    array<std::uint64_t, 4> a{};
    void put(int i) { a[i / 64] |= std::uint64_t{1} << (i % 64); }
    bool empty() const { return !(a[0] | a[1] | a[2] | a[3]); }
    int first() const {
        for (int i = 0; i < 4; ++i) {
            if (a[i]) {
                return 64 * i + std::countr_zero(a[i]);
            }
        }
        return -1;
    }
    int count() const {
        return std::popcount(a[0]) + std::popcount(a[1]) + std::popcount(a[2]) +
               std::popcount(a[3]);
    }
    Set minus(const Set& b) const {
        Set r;
        for (int i = 0; i < 4; ++i) {
            r.a[i] = a[i] & ~b.a[i];
        }
        return r;
    }
    Set intersect(const Set& b) const {
        Set r;
        for (int i = 0; i < 4; ++i) {
            r.a[i] = a[i] & b.a[i];
        }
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
                if (d <= 1) {
                    b1[i].put(j);
                }
                if (d <= 2) {
                    b2[i].put(j);
                }
                if (j >= i) {
                    greater_equal[i].put(j);
                }
                for (int h = 0; h <= d; ++h) {
                    far[h][i].put(j);
                }
            }
            require(b1[i].count() == 11 && b2[i].count() == 51, "ball volume");
            int index = 0;
            for (int j = 0; j < tail; ++j) {
                if (dist[i][j] <= 1) {
                    near[i][index++] = j;
                }
            }
            // Digit zero is the least significant ternary digit.
            int q = i;
            for (int j = 0; j < suffix; ++j, q /= 3) {
                int a = q % 3, b = (q / 3) % 3;
                if (a == 0) {
                    zeros[i] |= 1u << j;
                }
                if (a == 2) {
                    twos[i] |= 1u << j;
                }
                if (j + 1 == suffix) {
                    continue;
                }
                if (a == b) {
                    ties[i] |= 1u << j;
                }
                if (a < b) {
                    reversed[i] |= 1u << j;
                }
            }
            for (int z = 0; z < 32; ++z) {
                for (int t = 0; t < 16; ++t) {
                    if (!(twos[i] & z) && !(reversed[i] & t)) {
                        legal[z][t].put(i);
                    }
                }
            }
        }
    }
};

const Cube cube;

// A two-coordinate prefix is 3*i+j. Group 0 has one zero, group 1 none.
constexpr int pref[2][4] = {{1, 2, 3, 6}, {4, 5, 7, 8}};
constexpr int full = 511;
struct Stock {
    int a = 0, b = 0, c = 0, d = 0;
    void change(int kind, int inc) {
        if (kind == 0) {
            a += inc;
        }
        if (kind == 1) {
            b += inc;
        }
        if (kind == 2) {
            c += inc;
        }
        if (kind == 3) {
            d += inc;
        }
    }
    int id() const {
        return ((std::min(a, 3) * 3 + std::min(b, 2)) * 5 + std::min(c, 4)) * 5 +
               std::min(d, 4);
    }
};

// A distance-two suffix covers one cross, a distance-three suffix one
// singleton. Enumerate the distinct crosses. Then spend the two types
// of singletons on the corresponding parts of what is left.
struct Price {
    // Encode unassigned contributors to each fiber in four nibbles.
    // A high-bit carry flags complete coverage from distance <= 1.
    unsigned step[2][tail][tail]{};
    std::uint8_t lo[1 << 16]{};
    int axis = 0, square = 0, remove[4][4]{};
    std::uint8_t cost[300][512]{};
    Price() {
        for (int g = 0; g < 2; ++g) {
            for (int w = 0; w < tail; ++w) {
                for (int q = 0; q < tail; ++q) {
                    int x = cube.dist[w][q];
                    step[g][w][q] = x < 2   ? 65536u
                                    : x > 3 ? 0u
                                            : 1u << (4 * g + 8 * (x - 2));
                }
            }
        }
        for (int g = 0; g < 2; ++g) {
            for (int i = 0; i < 4; ++i) {
                int x = pref[g][i];
                (g ? square : axis) |= 1 << x;
                remove[g + 2][i] = 1 << x;
                for (int y = 0; y < 9; ++y) {
                    if (x / 3 == y / 3 || x % 3 == y % 3) {
                        remove[g][i] |= 1 << y;
                    }
                }
            }
        }
        for (int a = 0; a <= 3; ++a) {
            for (int b = 0; b <= 2; ++b) {
                std::set<int> masks;
                for (unsigned p = 0; p < 16; ++p) {
                    if (std::popcount(p) == a) {
                        for (unsigned q = 0; q < 16; ++q) {
                            if (std::popcount(q) == b) {
                                int mask = full;
                                for (int i = 0; i < 4; ++i) {
                                    if ((p >> i) & 1) {
                                        mask &= ~remove[0][i];
                                    }
                                    if ((q >> i) & 1) {
                                        mask &= ~remove[1][i];
                                    }
                                }
                                masks.insert(mask);
                            }
                        }
                    }
                }
                for (int c = 0; c <= 4; ++c) {
                    for (int d = 0; d <= 4; ++d) {
                        int id = Stock{a, b, c, d}.id();
                        for (int m = 0; m <= full; ++m) {
                            int best = 9;
                            for (int v : masks) {
                                int left = v & m;
                                int err =
                                    (left & 1) +
                                    std::max(0, std::popcount(unsigned(left & axis)) - c) +
                                    std::max(0, std::popcount(unsigned(left & square)) - d);
                                best = std::min(best, err);
                            }
                            cost[id][m] = std::uint8_t(best);
                        }
                    }
                }
            }
        }
        for (int j = 0; j < 65536; ++j) {
            Stock k{j & 15, (j >> 4) & 15, (j >> 8) & 15, j >> 12};
            lo[j] = cost[k.id()][full];
        }
    }
};
const Price price;
using Tails = array<Word, rows>;

std::string trits(int x) {
    std::string r;
    for (int k = 0; k < width; ++k) {
        r.push_back(char('0' + x % 3));
        x /= 3;
    }
    std::reverse(r.begin(), r.end());
    return r;
}

struct Restorer {
    bool quiet = false;
    int cached = 0;
    unsigned start[rows][tail]{};
    int prefix[rows]{}, left[rows + 1][tail]{}, index[rows]{};
    int kind[rows][tail]{}, prior[rows][tail]{}, active[tail]{};
    int used = 0, large = 0, limit = 6;
    Tails suffixes{};
    Count reviewed = 0, viable = 0, leaves = 0;
    array<Count, 7> totals{};
    std::set<Tails> solutions;

    void verify(int defect) {
        Tails w;
        for (int i = 0; i < rows; ++i) {
            w[i] = pref[i >= large][prefix[i]] * tail + suffixes[i];
        }
        std::sort(w.begin(), w.end());
        int h = holes(vector<Word>(w.begin(), w.end()));
        require(h == defect, "inconsistent Cartesian distance");
        ++totals[h];
        ++leaves;
        if (solutions.insert(w).second && !quiet) {
            cout << "found " << h;
            for (auto x : w) {
                cout << ' ' << trits(x);
            }
            cout << '\n';
        }
    }

    void assign(int n, int best) {
        if (n == rows) {
            verify(best);
            return;
        }
        int i = index[n];
        for (int j = 0; j < (n ? 4 : 1); ++j) {
            int loss = 0;
            for (int k = 0; k < used; ++k) {
                int q = active[k];
                int miss = left[n][q];
                if (kind[n][q] >= 0) {
                    miss &= ~price.remove[kind[n][q]][j];
                }
                left[n + 1][q] = miss;
                loss += price.cost[prior[n][q]][miss];
                if (loss > limit) {
                    break;
                }
            }
            if (loss <= limit) {
                require(loss >= best, "loss decreased");
                prefix[i] = j;
                assign(n + 1, loss);
            }
        }
    }

    void run(const Tails& w, int ell) {
        ++reviewed;
        int same = 0;
        if (ell == large) {
            while (same < cached && w[same] == suffixes[same]) {
                ++same;
            }
        }
        large = ell;
        suffixes = w;
        for (int n = same; n < rows - 1; ++n) {
            const auto& z = price.step[n >= ell][w[n]];
            for (int q = 0; q < tail; ++q) {
                start[n + 1][q] = start[n][q] + z[q];
            }
        }
        cached = rows - 1;
        int lower = 0;
        for (int q = 0; q < tail; ++q) {
            unsigned v = start[rows - 1][q] + price.step[1][w[rows - 1]][q];
            if (v < 65536) {
                lower += price.lo[v];
            }
            if (lower > limit) {
                return;
            }
        }
        used = 0;
        int bound = 0;
        // The queries are independent until entire prefixes are chosen.
        // Early return saves restoring most tail multisets.
        int score[rows]{};
        for (int q = 0; q < tail; ++q) {
            Stock stock;
            int i = 0;
            for (; i < rows; ++i) {
                int h = cube.dist[w[i]][q];
                if (h <= 1) {
                    break;
                }
                if (h <= 3) {
                    stock.change(2 * (h - 2) + (i >= large), 1);
                }
            }
            if (i != rows) {
                continue;
            }
            bound += price.cost[stock.id()][full];
            if (bound > limit) {
                return;
            }
            active[used++] = q;
            int importance = 400 / (1 + 3 * (stock.a + stock.b) + stock.c + stock.d);
            for (i = 0; i < rows; ++i) {
                int h = cube.dist[w[i]][q];
                if (h <= 3) {
                    score[i] += importance * (h == 2 ? 3 : 1);
                }
            }
        }
        require(lower == bound, "suffix price mismatch");
        ++viable;
        std::iota(index, index + rows, 0);
        std::sort(index, index + rows, [&](int a, int b) {
            return score[a] == score[b] ? a < b : score[a] > score[b];
        });
        for (int k = 0; k < used; ++k) {
            int q = active[k];
            left[0][q] = full;
            Stock stock;
            for (int n = rows - 1; n >= 0; --n) {
                int i = index[n], h = cube.dist[w[i]][q];
                prior[n][q] = stock.id();
                kind[n][q] = h <= 3 ? 2 * (h - 2) + (i >= large) : -1;
                stock.change(kind[n][q], 1);
            }
        }
        assign(0, bound);
    }
};

// Enumerate multisets of the actual large balls, with repeats.
// Branch on a small ball of largest marginal gain in the intended
// completion. Break ties by center index, and forbid all alternatives
// that would have been selected first. Duplicate small balls can
// affect the test only as arbitrary padding once the slice suffices.
class Slice {
    Tails w{};
    Restorer restore;
    int large = 0, minimum = 0, allowed = 0;
    Count tuples = 0, partial = 0;
    void fill(int n, int start, const Set& barred) {
        if (n == rows) {
            restore.run(w, large);
            return;
        }
        for (int v = start; v < tail; ++v) {
            if (!((barred.a[v / 64] >> (v % 64)) & 1)) {
                w[n] = v;
                fill(n + 1, v, barred);
            }
        }
    }

    void close(int n, Set open, int budget, Set barred) {
        int count = open.count();
        if (count <= budget) {
            ++partial;
            fill(n, 0, barred);
            return;
        }
        int r = rows - n;
        if (count > 11 * r + budget) {
            return;
        }
        auto pack = open;
        for (int j = 0; j < r + budget && !pack.empty(); ++j) {
            pack = pack.minus(cube.b2[pack.first()]);
        }
        if (!pack.empty()) {
            return;
        }
        // The r best current gains also bound the entire residual union.
        int need = count - budget;
        int threshold = (need + r - 1) / r;
        int freq[12]{};
        int choices[tail], gain[tail], nchoices = 0;
        for (int v = 0; v < tail; ++v) {
            int g = open.intersect(cube.b1[v]).count();
            ++freq[g];
            if (g >= threshold && !((barred.a[v / 64] >> (v % 64)) & 1)) {
                choices[nchoices] = v;
                gain[nchoices++] = g;
            }
        }
        if (!nchoices) {
            return;
        }
        int cap = 0, slots = r;
        for (int g = 11; g && slots; --g) {
            int take = std::min(slots, freq[g]);
            cap += g * take;
            slots -= take;
        }
        if (cap < need) {
            return;
        }
        for (int g = 11; g >= threshold; --g) {
            if (freq[g]) {
                for (int i = 0; i < nchoices; ++i) {
                    if (gain[i] == g) {
                        int v = choices[i];
                        w[n] = v;
                        close(n + 1, open.minus(cube.b1[v]), budget, barred);
                        barred.put(v);
                    }
                }
            }
        }
    }

    void extend(int n, Set open, Set possible, Mask zero, Mask tie) {
        if (n == large) {
            ++tuples;
            close(n, open, allowed, Set{});
            return;
        }
        Set next = possible.intersect(cube.legal[zero][tie]);
        while (!next.empty()) {
            int v = next.first();
            next.a[v / 64] &= next.a[v / 64] - 1;
            w[n] = v;
            auto valid =
                possible.intersect(cube.greater_equal[v]).intersect(cube.far[minimum][v]);
            extend(n + 1, open.minus(cube.b2[v]), valid, zero & cube.zeros[v],
                   tie & cube.ties[v]);
        }
    }

  public:
    void run(int ell, int d) {
        large = ell;
        minimum = d;
        allowed = ell == 7 ? 3 : 6;
        int y = 0;
        for (int i = 0; i < d; ++i) {
            y = 3 * y + 1;
        }
        w[0] = 0;
        w[1] = y;
        auto possible =
            cube.greater_equal[y].intersect(cube.far[d][0]).intersect(cube.far[d][y]);
        extend(2, cube.all.minus(cube.b2[0]).minus(cube.b2[y]), possible, cube.zeros[y],
               cube.ties[y]);
        cout << "summary " << large << ' ' << d << ' ' << tuples << ' ' << partial << ' '
             << restore.reviewed << ' ' << restore.viable << ' ' << restore.leaves << ' '
             << restore.solutions.size() << '\n';
        cout.flush();
    }
};

// All light cells now have support seven and contain at least four
// holes. Under the six-hole hypothesis their coordinate specifications
// must agree wherever they constrain the same coordinate.
struct Column {
    array<int, rows> symbols{};
    array<Mask, 3> block{};
    array<int, 3> size{};
    Mask down = 0, equal = 0;
};

class Dense {
    vector<Column> cols;
    array<int, width> chosen{};
    array<Count, width + 1> nodes{};
    Count minimum = space;
    void generate(Column col, int pos, int max_digit) {
        if (pos == rows) {
            for (int s : col.size) {
                if (s < 2) {
                    return;
                }
            }
            cols.push_back(col);
            return;
        }
        for (int a = 0; a <= std::min(2, max_digit + 1); ++a) {
            Column v = col;
            v.symbols[pos] = a;
            v.block[a] |= 1u << pos;
            ++v.size[a];
            if (pos && a < col.symbols[pos - 1]) {
                v.down |= 1u << pos;
            }
            if (pos && a == col.symbols[pos - 1]) {
                v.equal |= 1u << pos;
            }
            generate(v, pos + 1, std::max(a, max_digit));
        }
    }
    // The common symbol on the heavy-overlap cells is remembered
    // for each chosen column. Labels use 1..3, with 0 meaning unset.
    using Marks = array<int, width>;
    bool allow(int n, int j, Marks& m) const {
        const auto& b = cols[j];
        for (int k = 0; k < n; ++k) {
            const auto& a = cols[chosen[k]];
            for (int u = 0; u < 3; ++u) {
                for (int v = 0; v < 3; ++v) {
                    if (a.block[u] & b.block[v]) {
                        continue;
                    }
                    int s = a.size[u] + b.size[v];
                    if (s > 7) {
                        continue;
                    }
                    if (s < 7 || (m[k] && m[k] != u + 1) || (m[n] && m[n] != v + 1)) {
                        return false;
                    }
                    m[k] = u + 1;
                    m[n] = v + 1;
                }
            }
        }
        return true;
    }
    void search(int n, Mask ties, const vector<int>& pool, Marks labels) {
        ++nodes[n];
        if (n == width) {
            vector<Word> code(rows, 0);
            for (int i : chosen) {
                for (int r = 0; r < rows; ++r) {
                    code[r] = 3 * code[r] + cols[i].symbols[r];
                }
            }
            int loss = holes(code);
            minimum = std::min(minimum, Count(loss));
            require(loss > 6, "dense candidate");
            return;
        }
        vector<int> next;
        for (int t = 0; t + width - n <= int(pool.size()); ++t) {
            int j = pool[t];
            if (cols[j].down & ties) {
                continue;
            }
            auto m = labels;
            if (!allow(n, j, m)) {
                continue;
            }
            chosen[n] = j;
            next.clear();
            if (n + 1 < width) {
                for (int u = t + 1; u < int(pool.size()); ++u) {
                    auto z = m;
                    if (allow(n + 1, pool[u], z)) {
                        next.push_back(pool[u]);
                    }
                }
            }
            search(n + 1, ties & cols[j].equal, next, m);
        }
    }

  public:
    void run() {
        generate(Column{}, 0, -1);
        vector<int> pool(cols.size());
        std::iota(pool.begin(), pool.end(), 0);
        search(0, (1u << rows) - 2, pool, Marks{});
        cout << "dense " << cols.size();
        for (auto x : nodes) {
            cout << ' ' << x;
        }
        cout << " min " << minimum << '\n' << std::flush;
    }
};

// Independently test the compressed price table by allowing the four
// individual prefix choices for each contributor, one at a time.
void controls() {
    int checked = 0;
    for (int a = 0; a <= rows; ++a) {
        for (int b = 0; a + b <= rows; ++b) {
            for (int c = 0; a + b + c <= rows; ++c) {
                for (int d = 0; a + b + c + d <= rows; ++d) {
                    Stock k{a, b, c, d};
                    for (int m = 0; m <= full; ++m) {
                        int best = std::popcount(unsigned(m));
                        if (a + b + c + d) {
                            int g = a ? 0 : b ? 1 : c ? 2 : 3;
                            Stock less = k;
                            less.change(g, -1);
                            best = 9;
                            for (int j = 0; j < 4; ++j) {
                                int hit = 0;
                                for (int y = 0; y < 9; ++y) {
                                    if (distance(y, pref[g % 2][j]) <= 1 - g / 2) {
                                        hit |= 1 << y;
                                    }
                                }
                                best = std::min(best, int(price.cost[less.id()][m & ~hit]));
                            }
                        }
                        require(best == price.cost[k.id()][m], "price recursion");
                        ++checked;
                    }
                }
            }
        }
    }
    // One of the previously known plateau codes. The exclusion search
    // uses no information about it. Recover erased columns and ensure
    // that a smaller budget rejects each of the same inputs.
    const array<std::string, rows> words{"0000011", "0000102", "0000220", "0002121",
                                         "1111022", "1111110", "1111201", "2222000",
                                         "1112212", "2220121", "2221212"};
    vector<int> code;
    for (const auto& x : words) {
        code.push_back(std::stoi(x, nullptr, 3));
    }
    require(holes(code) == 6, "positive fixture");
    int recovered = 0;
    for (int i = 0; i < width; ++i) {
        for (int j = i + 1; j < width; ++j) {
            for (char x : {'0', '1', '2'}) {
                for (char y : {'0', '1', '2'}) {
                    if (std::any_of(words.begin(), words.end(), [&](const auto& w) {
                            return w[i] == x && w[j] == y;
                        })) {
                        continue;
                    }
                    Tails w{};
                    int p = 0, n = 0;
                    for (bool large : {true, false}) {
                        for (const auto& s : words) {
                            if ((s[i] == x || s[j] == y) != large) {
                                continue;
                            }
                            int v = 0;
                            for (int h = 0; h < width; ++h) {
                                if (h != i && h != j) {
                                    v = 3 * v + (s[h] - '0');
                                }
                            }
                            w[p++] = v;
                        }
                        if (large) {
                            n = p;
                        }
                    }
                    if (n > 7) {
                        continue;
                    }
                    Restorer good;
                    good.quiet = true;
                    good.run(w, n);
                    require(good.leaves > 0, "failed to restore a known configuration");
                    Restorer tight;
                    tight.quiet = true;
                    tight.limit = 5;
                    tight.run(w, n);
                    require(!tight.leaves, "unexpected tighter solution");
                    ++recovered;
                }
            }
        }
    }
    require(recovered == 12, "control count");
    cout << "controls " << checked << " prices " << recovered << " restorations\n";
}

} // namespace
int main(int argc, char** argv) {
    try {
        std::string mode = argc > 1 ? argv[1] : "all";
        controls();
        if (mode == "control" && argc == 2) {
            return 0;
        }
        if (mode == "part" && argc == 4) {
            int ell = std::stoi(argv[2]), d = std::stoi(argv[3]);
            require(ell >= 3 && ell <= 7 && d >= 0 && d <= 5,
                    "part <ell in 3..7> <d in 0..5>");
            Slice{}.run(ell, d);
            return 0;
        }
        require(argc <= 2 && (mode == "all" || mode == "graph" || mode == "slices"),
                "usage: minimum-defect [all|control|graph|slices|part GROUP DISTANCE]");
        if (mode != "slices") {
            Dense{}.run();
        }
        if (mode != "graph") {
            for (int ell = 3; ell <= 7; ++ell) {
                for (int d = 0; d <= 5; ++d) {
                    Slice{}.run(ell, d);
                }
            }
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
