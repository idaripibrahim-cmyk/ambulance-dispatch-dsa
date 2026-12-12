/*
 * =====================================================================
 *  EMERGENCY AMBULANCE DISPATCH SYSTEM — DSA BENCHMARK (C++17)
 * =====================================================================
 *  Real-world problem:
 *    A city emergency centre (e.g. Cikarang / Jababeka area) must
 *      (1) find a patient's medical record (MRN) instantly,
 *      (2) decide which emergency call is served first, and
 *      (3) send the ambulance along the FASTEST road route.
 *
 *  Data structures & algorithms used:
 *    - Array (linear / binary search), BST, AVL Tree, Hash Table
 *    - Proposed improvement: Hybrid Index = Hash Table + AVL Tree
 *    - Queue (FIFO dispatch, BFS), Priority Queue / Min-Heap (triage)
 *    - Graph + Dijkstra (O(V^2) array version vs O((V+E) log V) heap)
 *    - Stack (path reconstruction, iterative tree deletion)
 *
 *  Experiment method:
 *    - Every timing = 100 repetitions (after 1 warm-up run),
 *      reported as mean and median in microseconds.
 *    - Every structure also counts its primary operations ("work"),
 *      which is compared with the theoretical formula to verify O(...).
 *    - Every result is cross-checked; [PASS]/[FAIL] is printed.
 *
 *  Build : g++ -std=c++17 -O2 -Wall -Wextra -o ambulance ambulance_dispatch.cpp
 *  Run   : ./ambulance        (interactive menu)
 *          ./ambulance all    (run every demo once)
 * =====================================================================
 */
#include <algorithm>
#include <array>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <queue>
#include <random>
#include <sstream>
#include <stack>
#include <string>
#include <utility>
#include <vector>

using namespace std;
using Clock = chrono::steady_clock;

// =====================================================================
// 0. BENCHMARK HELPERS
// =====================================================================
static volatile uint64_t g_sink = 0;   // stops the compiler deleting timed code
static int g_pass = 0, g_fail = 0;
const int REPS = 100;                  // "repeat the experiment 100 times"
const uint32_t SEED = 20261212;

void check(bool ok, const string& what) {
    cout << (ok ? "  [PASS] " : "  [FAIL] ") << what << "\n";
    if (ok) g_pass++; else g_fail++;
}

struct TimeStats {
    double mean_us;
    double median_us;
};

// Runs fn() once as warm-up, then "reps" times; returns mean & median (us).
template <typename Fn>
TimeStats measure(Fn fn, int reps = REPS) {
    g_sink = g_sink + fn();
    vector<double> t;
    t.reserve(reps);
    for (int r = 0; r < reps; ++r) {
        auto t0 = Clock::now();
        uint64_t v = fn();
        auto t1 = Clock::now();
        g_sink = g_sink + v;
        t.push_back(chrono::duration<double, micro>(t1 - t0).count());
    }
    double mean = accumulate(t.begin(), t.end(), 0.0) / reps;
    sort(t.begin(), t.end());
    double median = (reps % 2) ? t[reps / 2] : (t[reps / 2 - 1] + t[reps / 2]) / 2.0;
    return {mean, median};
}

// Portable random helpers. std::mt19937 produces the same numbers on every
// compiler, but std::uniform_int_distribution and std::shuffle do NOT (GCC and
// Clang give different results). Our own versions make every result identical
// on any compiler (Mac, Windows, OneCompiler, ...).
uint32_t rand_below(mt19937& rng, uint32_t n) {        // unbiased integer in [0, n)
    const uint32_t limit = UINT32_MAX - (UINT32_MAX % n);
    uint32_t x;
    do { x = static_cast<uint32_t>(rng()); } while (x >= limit);
    return x % n;
}

int rand_range(mt19937& rng, int lo, int hi) {           // integer in [lo, hi]
    return lo + static_cast<int>(rand_below(rng, static_cast<uint32_t>(hi - lo + 1)));
}

template <typename T>
void shuffle_vec(vector<T>& v, mt19937& rng) {           // Fisher-Yates shuffle
    for (size_t i = v.size(); i > 1; --i) {
        size_t j = rand_below(rng, static_cast<uint32_t>(i));
        swap(v[i - 1], v[j]);
    }
}

void header(const string& title) {
    cout << "\n" << string(78, '=') << "\n " << title << "\n" << string(78, '=') << "\n";
}

// Number -> text with a fixed number of decimals (used for table cells).
string fx(double v, int decimals = 2) {
    ostringstream s;
    s << fixed << setprecision(decimals) << v;
    return s.str();
}

// Prints a boxed table whose columns are as wide as their longest cell.
//   +---------------+-------------+
//   | Structure     | Steps/query |
//   +---------------+-------------+
//   | Linear Search |     5175.09 |
//   +---------------+-------------+
class TextTable {
    vector<string> head_;
    vector<bool> right_;               // true = right-aligned column (numbers)
    vector<vector<string>> rows_;      // an empty row is drawn as a separator line

public:
    TextTable(vector<string> head, vector<bool> right) : head_(std::move(head)), right_(std::move(right)) {}
    void add(vector<string> row) { rows_.push_back(std::move(row)); }
    void separator() { rows_.push_back({}); }

    void print() const {
        vector<size_t> w(head_.size());
        for (size_t i = 0; i < head_.size(); ++i) w[i] = head_[i].size();
        for (const auto& r : rows_)
            for (size_t i = 0; i < r.size() && i < w.size(); ++i) w[i] = max(w[i], r[i].size());

        auto line = [&]() {
            cout << "  +";
            for (size_t x : w) cout << string(x + 2, '-') << '+';
            cout << "\n";
        };
        auto cells = [&](const vector<string>& r) {
            cout << "  |";
            for (size_t i = 0; i < w.size(); ++i) {
                const string cell = i < r.size() ? r[i] : "";
                const string pad(w[i] - cell.size(), ' ');
                cout << ' ' << (right_[i] ? pad + cell : cell + pad) << " |";
            }
            cout << "\n";
        };
        line();
        cells(head_);
        line();
        for (const auto& r : rows_) {
            if (r.empty()) line();
            else cells(r);
        }
        line();
    }
};

// =====================================================================
// 1. PATIENT MEDICAL RECORD NUMBERS (MRN)
//    MRN = 100000 + 3*i  ->  every registered MRN satisfies (MRN-100000) % 3 == 0.
//    A "miss" query uses MRN+1, which can never be registered.
// =====================================================================
const int MRN_BASE = 100000;
const int MRN_STEP = 3;

vector<int> make_mrns(size_t n, bool shuffled, uint32_t seed) {
    vector<int> v(n);
    for (size_t i = 0; i < n; ++i) v[i] = MRN_BASE + MRN_STEP * static_cast<int>(i);
    if (shuffled) {
        mt19937 rng(seed);
        shuffle_vec(v, rng);
    }
    return v;
}

bool is_registered(int q, size_t n) {
    long long d = static_cast<long long>(q) - MRN_BASE;
    return d >= 0 && d % MRN_STEP == 0 && static_cast<size_t>(d / MRN_STEP) < n;
}

vector<int> make_queries(const vector<int>& keys, size_t q, double hit_rate, uint32_t seed) {
    mt19937 rng(seed);
    size_t hits = static_cast<size_t>(q * hit_rate);
    vector<int> out(q);
    for (size_t i = 0; i < q; ++i) {
        int k = keys[rand_below(rng, static_cast<uint32_t>(keys.size()))];
        out[i] = (i < hits) ? k : k + 1;
    }
    shuffle_vec(out, rng);
    return out;
}

// ---------- Array searches ----------
bool linear_search(const vector<int>& a, int key, uint64_t& work) {
    for (int x : a) {
        work++;
        if (x == key) return true;
    }
    return false;
}

// Recurrence: T(n) = T(n/2) + 1  ->  T(n) = O(log n)
bool binary_search_count(const vector<int>& a, int key, uint64_t& work) {
    int lo = 0, hi = static_cast<int>(a.size()) - 1;
    while (lo <= hi) {
        work++;
        int mid = lo + (hi - lo) / 2;
        if (a[mid] == key) return true;
        if (a[mid] < key) lo = mid + 1;
        else hi = mid - 1;
    }
    return false;
}

// =====================================================================
// 2. ORDINARY BST & AVL TREE
// =====================================================================
struct TNode {
    int key;
    int height;
    TNode* left;
    TNode* right;
    explicit TNode(int k) : key(k), height(1), left(nullptr), right(nullptr) {}
};

int h(const TNode* n) { return n ? n->height : 0; }
void update_height(TNode* n) { n->height = 1 + max(h(n->left), h(n->right)); }

// Iterative delete with an explicit STACK (no deep recursion on a degenerate BST).
void free_tree(TNode* root) {
    stack<TNode*> st;
    if (root) st.push(root);
    while (!st.empty()) {
        TNode* n = st.top();
        st.pop();
        if (n->left) st.push(n->left);
        if (n->right) st.push(n->right);
        delete n;
    }
}

bool tree_search(const TNode* cur, int key, uint64_t& work) {
    while (cur) {
        work++;
        if (key == cur->key) return true;
        cur = (key < cur->key) ? cur->left : cur->right;
    }
    return false;
}

class BST {
    TNode* root = nullptr;
    size_t count = 0;
    int max_depth = 0;

public:
    BST() = default;
    BST(const BST&) = delete;
    BST& operator=(const BST&) = delete;
    ~BST() { free_tree(root); }

    // Iterative insert: worst case O(n) when keys arrive in sorted order.
    bool insert(int key) {
        TNode** cur = &root;
        int depth = 1;
        while (*cur) {
            if (key == (*cur)->key) return false;
            cur = (key < (*cur)->key) ? &(*cur)->left : &(*cur)->right;
            depth++;
        }
        *cur = new TNode(key);
        count++;
        max_depth = max(max_depth, depth);
        return true;
    }
    bool contains(int key, uint64_t& work) const { return tree_search(root, key, work); }
    int height() const { return max_depth; }
    size_t size() const { return count; }
};

class AVL {
    TNode* root = nullptr;
    size_t count = 0;
    uint64_t rotations = 0;

    TNode* rotate_right(TNode* y) {
        TNode* x = y->left;
        y->left = x->right;
        x->right = y;
        update_height(y);
        update_height(x);
        rotations++;
        return x;
    }
    TNode* rotate_left(TNode* x) {
        TNode* y = x->right;
        x->right = y->left;
        y->left = x;
        update_height(x);
        update_height(y);
        rotations++;
        return y;
    }
    TNode* rebalance(TNode* n) {
        update_height(n);
        int bal = h(n->left) - h(n->right);
        if (bal > 1) {                                            // left heavy
            if (h(n->left->left) < h(n->left->right))             // LR case
                n->left = rotate_left(n->left);
            return rotate_right(n);                               // LL case
        }
        if (bal < -1) {                                           // right heavy
            if (h(n->right->right) < h(n->right->left))           // RL case
                n->right = rotate_right(n->right);
            return rotate_left(n);                                // RR case
        }
        return n;
    }
    TNode* insert_rec(TNode* n, int key, bool& added) {
        if (!n) {
            added = true;
            return new TNode(key);
        }
        if (key < n->key) n->left = insert_rec(n->left, key, added);
        else if (key > n->key) n->right = insert_rec(n->right, key, added);
        else return n;                                            // duplicate MRN
        return rebalance(n);
    }
    // In-order walk that skips subtrees outside [lo, hi]:  O(log n + k)
    void range_rec(const TNode* n, int lo, int hi, vector<int>& out, uint64_t& work) const {
        if (!n) return;
        work++;
        if (lo < n->key) range_rec(n->left, lo, hi, out, work);
        if (lo <= n->key && n->key <= hi) out.push_back(n->key);
        if (n->key < hi) range_rec(n->right, lo, hi, out, work);
    }
    bool validate_rec(const TNode* n, long long lo, long long hi, int& height) const {
        if (!n) {
            height = 0;
            return true;
        }
        if (n->key <= lo || n->key >= hi) return false;          // BST order
        int hl = 0, hr = 0;
        if (!validate_rec(n->left, lo, n->key, hl)) return false;
        if (!validate_rec(n->right, n->key, hi, hr)) return false;
        if (abs(hl - hr) > 1) return false;                       // AVL balance
        height = 1 + max(hl, hr);
        return height == n->height;                               // stored height
    }

public:
    AVL() = default;
    AVL(const AVL&) = delete;
    AVL& operator=(const AVL&) = delete;
    ~AVL() { free_tree(root); }

    bool insert(int key) {
        bool added = false;
        root = insert_rec(root, key, added);
        if (added) count++;
        return added;
    }
    bool contains(int key, uint64_t& work) const { return tree_search(root, key, work); }
    void range_query(int lo, int hi, vector<int>& out, uint64_t& work) const {
        range_rec(root, lo, hi, out, work);
    }
    bool validate() const {
        int hh = 0;
        return validate_rec(root, LLONG_MIN, LLONG_MAX, hh);
    }
    int height() const { return h(root); }
    size_t size() const { return count; }
    uint64_t rotation_count() const { return rotations; }
    size_t memory_bytes() const { return count * sizeof(TNode); }
};

// =====================================================================
// 3. HASH TABLE (open addressing, linear probing, load factor <= 0.5)
// =====================================================================
class HashIndex {
    static constexpr int EMPTY = -1;   // MRNs are always positive
    vector<int> slots;
    size_t mask;
    size_t count = 0;

    static uint32_t mix(uint32_t x) {  // integer hash (good bit mixing)
        x ^= x >> 16;
        x *= 0x7feb352dU;
        x ^= x >> 15;
        x *= 0x846ca68bU;
        x ^= x >> 16;
        return x;
    }

public:
    explicit HashIndex(size_t expected) {
        size_t cap = 1;
        while (cap < expected * 2) cap <<= 1;   // capacity = power of 2, >= 2n
        slots.assign(cap, EMPTY);
        mask = cap - 1;
    }
    bool insert(int key) {
        size_t i = mix(static_cast<uint32_t>(key)) & mask;
        while (slots[i] != EMPTY) {
            if (slots[i] == key) return false;
            i = (i + 1) & mask;
        }
        slots[i] = key;
        count++;
        return true;
    }
    bool contains(int key, uint64_t& work) const {
        size_t i = mix(static_cast<uint32_t>(key)) & mask;
        while (true) {
            work++;
            if (slots[i] == EMPTY) return false;
            if (slots[i] == key) return true;
            i = (i + 1) & mask;
        }
    }
    // A hash table has no order, so a range query must scan every slot: O(capacity)
    void range_query(int lo, int hi, vector<int>& out, uint64_t& work) const {
        for (int s : slots) {
            work++;
            if (s != EMPTY && s >= lo && s <= hi) out.push_back(s);
        }
        sort(out.begin(), out.end());
    }
    double load() const { return static_cast<double>(count) / slots.size(); }
    size_t capacity() const { return slots.size(); }
    size_t memory_bytes() const { return slots.size() * sizeof(int); }
};

// =====================================================================
// DEMO 1: PATIENT RECORD LOOKUP (exact match)
// =====================================================================
void demo1_record_lookup() {
    const size_t N = 8192, Q = 256;
    auto keys = make_mrns(N, true, SEED);                 // records in arrival order
    auto queries = make_queries(keys, Q, 0.75, 901);
    vector<int> sorted_keys = keys;
    sort(sorted_keys.begin(), sorted_keys.end());

    BST bst;
    AVL avl;
    HashIndex ht(N);
    for (int k : keys) {
        bst.insert(k);
        avl.insert(k);
        ht.insert(k);
    }

    // ---- correctness + operation counting ----
    uint64_t w_lin = 0, w_bin = 0, w_bst = 0, w_avl = 0, w_hash = 0;
    size_t hits = 0;
    bool all_agree = true;
    for (int q : queries) {
        bool expect = is_registered(q, N);
        bool r1 = linear_search(keys, q, w_lin);
        bool r2 = binary_search_count(sorted_keys, q, w_bin);
        bool r3 = bst.contains(q, w_bst);
        bool r4 = avl.contains(q, w_avl);
        bool r5 = ht.contains(q, w_hash);
        if (r1 != expect || r2 != expect || r3 != expect || r4 != expect || r5 != expect)
            all_agree = false;
        if (expect) hits++;
    }

    // ---- 100-repetition timing ----
    auto t_lin = measure([&]() { uint64_t w = 0, f = 0; for (int q : queries) f += linear_search(keys, q, w); return f + w; });
    auto t_bin = measure([&]() { uint64_t w = 0, f = 0; for (int q : queries) f += binary_search_count(sorted_keys, q, w); return f + w; });
    auto t_bst = measure([&]() { uint64_t w = 0, f = 0; for (int q : queries) f += bst.contains(q, w); return f + w; });
    auto t_avl = measure([&]() { uint64_t w = 0, f = 0; for (int q : queries) f += avl.contains(q, w); return f + w; });
    auto t_ht  = measure([&]() { uint64_t w = 0, f = 0; for (int q : queries) f += ht.contains(q, w); return f + w; });

    // ---- theoretical expectation per query ----
    const double p = 0.75, n = static_cast<double>(N), lg = log2(n);
    const double a = ht.load();
    double th_lin  = p * (n + 1) / 2 + (1 - p) * n;                          // hit: (n+1)/2, miss: n
    double th_bin  = floor(lg) + 1;                                          // upper bound
    double th_bst  = 2 * log(n);                                             // ~1.39 log2 n (random order)
    double th_avl  = 1.44 * log2(n + 2);                                     // upper bound
    double th_hash = p * 0.5 * (1 + 1 / (1 - a)) + (1 - p) * 0.5 * (1 + 1 / ((1 - a) * (1 - a)));  // Knuth

    header("DEMO 1: PATIENT RECORD LOOKUP  (N=8,192 records | Q=256 queries | 75% hit)");
    TextTable table({"Structure", "Steps/query", "Theory", "Big-O", "Mean (us)", "Median (us)"},
                    {false, true, true, false, true, true});
    auto row = [&](const string& name, uint64_t work, const string& theory, const string& big, TimeStats t) {
        table.add({name, fx(static_cast<double>(work) / Q), theory, big, fx(t.mean_us), fx(t.median_us)});
    };
    row("Linear Search", w_lin,  "= " + fx(th_lin),  "O(n)",      t_lin);
    row("Binary Search", w_bin,  "<= " + fx(th_bin), "O(log n)",  t_bin);
    row("BST (random)",  w_bst,  "~ " + fx(th_bst),  "O(log n)*", t_bst);
    row("AVL Tree",      w_avl,  "<= " + fx(th_avl), "O(log n)",  t_avl);
    row("Hash Table",    w_hash, "~ " + fx(th_hash), "O(1) avg",  t_ht);
    table.print();
    cout << "  * BST is O(log n) only when MRNs arrive in random order (see Demo 2).\n";
    cout << "  Hash load factor = " << fixed << setprecision(2) << a << ", verified hits = " << hits << "/" << Q << "\n\n";

    check(all_agree, "All 5 structures return the same answer for every query");
    check(avl.validate(), "AVL tree satisfies BST order + |balance| <= 1 at every node");
    check(static_cast<double>(w_bin) / Q <= th_bin, "Binary search work <= floor(log2 n) + 1");
    check(static_cast<double>(w_avl) / Q <= th_avl, "AVL search work <= 1.44 log2(n+2)");
    check(fabs(static_cast<double>(w_lin) / Q - th_lin) / th_lin < 0.05, "Linear search work within 5% of theory");
    check(fabs(static_cast<double>(w_hash) / Q - th_hash) / th_hash < 0.25, "Hash probes close to Knuth's formula (within 25%)");
}

// =====================================================================
// DEMO 2: SEQUENTIAL MRN PROBLEM — ORDINARY BST vs AVL (doubling test)
//   Hospitals issue MRNs in increasing order, so a plain BST receives
//   SORTED input and degenerates into a linked list.
// =====================================================================
void demo2_bst_vs_avl() {
    header("DEMO 2: SEQUENTIAL MRN INSERTION — ORDINARY BST vs AVL (doubling n)");
    TextTable table({"n", "BST h", "AVL h", "AVL max", "BST visits", "x prev",
                     "AVL visits", "+ prev", "BST us", "AVL us"},
                    {true, true, true, true, true, true, true, true, true, true});

    const size_t sizes[] = {512, 1024, 2048, 4096};
    const size_t Q = 256;
    double prev_bst = 0, prev_avl = 0;
    bool bst_linear = true, avl_log = true, avl_valid = true, ratio_ok = true;

    for (size_t n : sizes) {
        auto keys = make_mrns(n, false, 0);              // SORTED arrival order
        BST bst;
        AVL avl;
        for (int k : keys) {
            bst.insert(k);
            avl.insert(k);
        }
        auto queries = make_queries(keys, Q, 1.0, SEED + static_cast<uint32_t>(n));  // timing sample

        uint64_t w_bst = 0, w_avl = 0;                   // exact average: search EVERY patient once
        for (int k : keys) {
            bst.contains(k, w_bst);
            avl.contains(k, w_avl);
        }
        double avg_bst = static_cast<double>(w_bst) / n;  // theory: (n + 1) / 2
        double avg_avl = static_cast<double>(w_avl) / n;
        double bound = 1.44 * log2(static_cast<double>(n) + 2);

        auto t_bst = measure([&]() { uint64_t w = 0; for (int q : queries) bst.contains(q, w); return w; });
        auto t_avl = measure([&]() { uint64_t w = 0; for (int q : queries) avl.contains(q, w); return w; });

        string bst_ratio = prev_bst > 0 ? fx(avg_bst / prev_bst) + "x" : "-";
        string avl_step = "-";
        if (prev_avl > 0) avl_step = (avg_avl >= prev_avl ? "+" : "") + fx(avg_avl - prev_avl);
        table.add({to_string(n), to_string(bst.height()), to_string(avl.height()), fx(bound), fx(avg_bst),
                   bst_ratio, fx(avg_avl), avl_step, fx(t_bst.mean_us), fx(t_avl.mean_us)});

        if (bst.height() != static_cast<int>(n)) bst_linear = false;
        if (avl.height() > bound) avl_log = false;
        if (!avl.validate()) avl_valid = false;
        if (prev_bst > 0 && fabs(avg_bst / prev_bst - 2.0) > 0.3) ratio_ok = false;
        prev_bst = avg_bst;
        prev_avl = avg_avl;
    }
    table.print();
    cout << "  h = tree height, AVL max = 1.44 log2(n + 2), visits = average over all n patients\n";
    cout << "\n  Doubling n doubles BST work (x2 -> O(n) per search),\n"
         << "  but adds only ~1 step to AVL work (+1 -> O(log n) per search).\n\n";
    check(bst_linear, "Ordinary BST height == n (degenerated into a linked list)");
    check(avl_log, "AVL height <= 1.44 log2(n+2) for every n");
    check(avl_valid, "AVL tree is valid (order + balance) for every n");
    check(ratio_ok, "BST work ratio ~2.0 when n doubles (empirical proof of O(n))");
}

// =====================================================================
// DEMO 3: PROPOSED IMPROVEMENT — HYBRID INDEX (HASH + AVL)
//   - Exact lookup "open patient MRN X"            -> Hash : O(1) average
//   - Range lookup "patients with MRN in [a, b]"   -> AVL  : O(log n + k)
//   - Insert new patient: both structures           -> O(log n)
// =====================================================================
void demo3_hybrid_index() {
    const size_t N = 8192, QE = 2048, QR = 20;
    const int WIDTH = 300;                                // ~100 patients per range
    auto keys = make_mrns(N, true, SEED);
    auto exact_q = make_queries(keys, QE, 0.75, 77);

    mt19937 rng(SEED + 3);
    vector<pair<int, int>> ranges(QR);
    for (auto& r : ranges) {
        int lo = rand_range(rng, MRN_BASE, MRN_BASE + MRN_STEP * static_cast<int>(N) - WIDTH);
        r = {lo, lo + WIDTH - 1};
    }

    AVL avl;
    HashIndex ht(N);
    for (int k : keys) {
        avl.insert(k);
        ht.insert(k);
    }

    // ---- correctness + work ----
    uint64_t we_avl = 0, we_ht = 0, wr_avl = 0, wr_ht = 0;
    bool exact_ok = true, range_ok = true;
    size_t total_found = 0;
    for (int q : exact_q) {
        bool e = is_registered(q, N);
        if (avl.contains(q, we_avl) != e || ht.contains(q, we_ht) != e) exact_ok = false;
    }
    for (auto& r : ranges) {
        vector<int> a, b;
        avl.range_query(r.first, r.second, a, wr_avl);
        ht.range_query(r.first, r.second, b, wr_ht);
        // brute-force expected count
        size_t expect = 0;
        for (int m = r.first; m <= r.second; ++m) expect += is_registered(m, N);
        if (a != b || a.size() != expect) range_ok = false;
        total_found += a.size();
    }

    // ---- 100-repetition timing ----
    auto te_avl = measure([&]() { uint64_t w = 0, f = 0; for (int q : exact_q) f += avl.contains(q, w); return f + w; });
    auto te_ht  = measure([&]() { uint64_t w = 0, f = 0; for (int q : exact_q) f += ht.contains(q, w); return f + w; });
    auto tr_avl = measure([&]() { uint64_t w = 0; vector<int> out; for (auto& r : ranges) { out.clear(); avl.range_query(r.first, r.second, out, w); } return w; });
    auto tr_ht  = measure([&]() { uint64_t w = 0; vector<int> out; for (auto& r : ranges) { out.clear(); ht.range_query(r.first, r.second, out, w); } return w; });

    double k = static_cast<double>(total_found) / QR;
    header("DEMO 3: IMPROVEMENT — HYBRID INDEX (HASH for exact + AVL for range)");
    cout << "  Exact queries: " << QE << " | Range queries: " << QR << " (avg k = "
         << fixed << setprecision(1) << k << " patients per range)\n\n";
    TextTable table({"Approach", "Exact steps", "Range steps", "Exact (us)", "Range (us)", "Memory (KB)"},
                    {false, true, true, true, true, true});
    auto row = [&](const string& name, double ew, double rw, double et, double rt, size_t mem) {
        table.add({name, fx(ew), fx(rw), fx(et), fx(rt), to_string(mem / 1024)});
    };
    double e_avl = static_cast<double>(we_avl) / QE, e_ht = static_cast<double>(we_ht) / QE;
    double r_avl = static_cast<double>(wr_avl) / QR, r_ht = static_cast<double>(wr_ht) / QR;
    row("AVL only", e_avl, r_avl, te_avl.mean_us, tr_avl.mean_us, avl.memory_bytes());
    row("Hash only", e_ht, r_ht, te_ht.mean_us, tr_ht.mean_us, ht.memory_bytes());
    row("Hybrid (Hash+AVL)", e_ht, r_avl, te_ht.mean_us, tr_avl.mean_us, avl.memory_bytes() + ht.memory_bytes());
    table.print();
    cout << "  Steps are averages per query.\n";
    cout << "\n  Theory: AVL range = O(log n + k) ~ " << fixed << setprecision(1)
         << 2 * log2(static_cast<double>(N)) + k << " visits | Hash range = O(capacity) = "
         << ht.capacity() << " slots\n";
    cout << "  Trade-off: Hybrid uses more memory and every insert updates 2 structures,\n"
         << "  but it gets the best of both: O(1) exact AND O(log n + k) range queries.\n\n";

    check(exact_ok, "Exact lookups: AVL and Hash agree with the ground truth");
    check(range_ok, "Range lookups: AVL result == Hash result == brute force");
    check(e_ht < e_avl, "Hybrid exact lookup does fewer steps than AVL only");
    check(r_avl < r_ht, "Hybrid range lookup does fewer steps than Hash only");
}

// =====================================================================
// DEMO 4: EMERGENCY CALL TRIAGE — QUEUE (FIFO) vs PRIORITY QUEUE (MIN-HEAP)
//   Severity 1 = critical (cardiac arrest) ... 5 = non-urgent.
//   One ambulance becomes free every minute.
// =====================================================================
struct Call {
    int id;
    int severity;
    int arrival;
};

struct TriageOrder {   // smaller severity first; ties -> earlier arrival first
    bool operator()(const Call& a, const Call& b) const {
        if (a.severity != b.severity) return a.severity > b.severity;
        if (a.arrival != b.arrival) return a.arrival > b.arrival;
        return a.id > b.id;
    }
};

vector<Call> make_calls(int minutes, uint32_t seed) {
    mt19937 rng(seed);
    auto pct = [&]() { return rand_range(rng, 0, 99); };
    vector<Call> calls;
    int id = 0;
    for (int t = 0; t < minutes; ++t) {
        int r = pct();
        int cnt = (r < 20) ? 0 : (r < 90 ? 1 : 2);   // mean 0.9 calls/minute
        for (int c = 0; c < cnt; ++c) {
            int s = pct();
            int sev = (s < 10) ? 1 : (s < 25) ? 2 : (s < 50) ? 3 : (s < 75) ? 4 : 5;
            calls.push_back({id++, sev, t});
        }
    }
    return calls;
}

struct SimResult {
    uint64_t served = 0, total_wait = 0;
    size_t max_queue = 0;
    array<uint64_t, 6> cnt{}, wait{}, max_wait{};
};

SimResult simulate(const vector<Call>& calls, bool use_priority) {
    queue<Call> fifo;
    priority_queue<Call, vector<Call>, TriageOrder> heap;
    auto qsize = [&]() { return use_priority ? heap.size() : fifo.size(); };
    SimResult r;
    size_t next = 0;
    for (int t = 0;; ++t) {
        while (next < calls.size() && calls[next].arrival == t) {
            if (use_priority) heap.push(calls[next]);
            else fifo.push(calls[next]);
            next++;
        }
        r.max_queue = max(r.max_queue, qsize());
        if (qsize() == 0) {
            if (next == calls.size()) break;
            continue;
        }
        Call c{};
        if (use_priority) { c = heap.top(); heap.pop(); }
        else { c = fifo.front(); fifo.pop(); }
        uint64_t w = static_cast<uint64_t>(t - c.arrival);
        r.served++;
        r.total_wait += w;
        r.cnt[c.severity]++;
        r.wait[c.severity] += w;
        r.max_wait[c.severity] = max(r.max_wait[c.severity], w);
    }
    return r;
}

void demo4_triage() {
    const int MINUTES = 20000;
    auto calls = make_calls(MINUTES, SEED);
    SimResult f = simulate(calls, false);
    SimResult p = simulate(calls, true);
    auto t_f = measure([&]() { return simulate(calls, false).total_wait; });
    auto t_p = measure([&]() { return simulate(calls, true).total_wait; });

    const char* names[] = {"", "1 Critical", "2 Emergency", "3 Urgent", "4 Semi-urgent", "5 Non-urgent"};
    header("DEMO 4: CALL TRIAGE — QUEUE (FIFO) vs PRIORITY QUEUE (MIN-HEAP)");
    cout << "  " << calls.size() << " calls in " << MINUTES << " minutes, 1 ambulance free per minute\n\n";
    TextTable table({"Severity", "Calls", "FIFO avg (min)", "Heap avg (min)", "FIFO max", "Heap max"},
                    {false, true, true, true, true, true});
    for (int s = 1; s <= 5; ++s) {
        table.add({names[s], to_string(f.cnt[s]),
                   fx(static_cast<double>(f.wait[s]) / f.cnt[s]), fx(static_cast<double>(p.wait[s]) / p.cnt[s]),
                   to_string(f.max_wait[s]), to_string(p.max_wait[s])});
    }
    table.separator();
    table.add({"All calls", to_string(f.served), fx(static_cast<double>(f.total_wait) / f.served),
               fx(static_cast<double>(p.total_wait) / p.served), "", ""});
    table.print();
    cout << "\n";
    cout << "  Max queue length : FIFO " << f.max_queue << " | Heap " << p.max_queue << "\n";
    cout << "  Push/pop cost    : Queue O(1) | Heap O(log n)\n";
    cout << "  Time (100 runs)  : FIFO mean " << fx(t_f.mean_us) << " us | Heap mean " << fx(t_p.mean_us) << " us\n";
    cout << "  Note: total average wait is IDENTICAL (same arrivals, 1 dispatch/minute),\n"
         << "        the heap only changes WHO waits — critical patients go first.\n\n";

    check(f.served == calls.size() && p.served == calls.size(), "Every call is served exactly once in both systems");
    check(f.total_wait == p.total_wait, "Conservation law: total waiting time FIFO == Heap");
    check(p.wait[1] * f.cnt[1] < f.wait[1] * p.cnt[1], "Critical patients wait less with the priority queue");
}

// =====================================================================
// DEMO 5: AMBULANCE ROUTING ON A CITY GRAPH
//   Intersections = vertices placed on an XY grid, roads = weighted edges
//   (travel time in minutes); ~8% of roads are closed.
// =====================================================================
const int INF = INT_MAX;

struct City {
    int W, H;
    vector<vector<pair<int, int>>> adj;   // (neighbor, minutes)
    size_t edges = 0;
    int id(int x, int y) const { return y * W + x; }
    int V() const { return W * H; }
};

City make_city(int W, int H, uint32_t seed) {
    City c{W, H, vector<vector<pair<int, int>>>(static_cast<size_t>(W) * H)};
    mt19937 rng(seed);
    auto add = [&](int a, int b) {
        if (rand_range(rng, 0, 99) < 8) return;           // road closed
        int w = rand_range(rng, 1, 9);                    // travel time 1..9 minutes
        c.adj[a].push_back({b, w});
        c.adj[b].push_back({a, w});
        c.edges++;
    };
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            if (x + 1 < W) add(c.id(x, y), c.id(x + 1, y));
            if (y + 1 < H) add(c.id(x, y), c.id(x, y + 1));
        }
    return c;
}

// BFS with a QUEUE: fewest intersections (ignores travel time)
void bfs(const City& c, int src, vector<int>& hops, vector<int>& parent, uint64_t& work) {
    hops.assign(c.V(), -1);
    parent.assign(c.V(), -1);
    queue<int> q;
    hops[src] = 0;
    q.push(src);
    while (!q.empty()) {
        int u = q.front();
        q.pop();
        for (const auto& e : c.adj[u]) {
            work++;
            if (hops[e.first] == -1) {
                hops[e.first] = hops[u] + 1;
                parent[e.first] = u;
                q.push(e.first);
            }
        }
    }
}

// Dijkstra with a plain array scan: O(V^2)
void dijkstra_array(const City& c, int src, vector<int>& dist, vector<int>& parent, uint64_t& work) {
    int V = c.V();
    dist.assign(V, INF);
    parent.assign(V, -1);
    vector<char> done(V, 0);
    dist[src] = 0;
    for (int it = 0; it < V; ++it) {
        int u = -1;
        for (int i = 0; i < V; ++i) {                     // find closest unvisited node
            work++;
            if (!done[i] && dist[i] != INF && (u == -1 || dist[i] < dist[u])) u = i;
        }
        if (u == -1) break;                                // rest is unreachable
        done[u] = 1;
        for (const auto& e : c.adj[u]) {                   // relaxation
            work++;
            if (!done[e.first] && dist[u] + e.second < dist[e.first]) {
                dist[e.first] = dist[u] + e.second;
                parent[e.first] = u;
            }
        }
    }
}

// Dijkstra with a binary MIN-HEAP: O((V + E) log V)
void dijkstra_heap(const City& c, int src, vector<int>& dist, vector<int>& parent, uint64_t& work) {
    dist.assign(c.V(), INF);
    parent.assign(c.V(), -1);
    using P = pair<int, int>;                              // (distance, node)
    priority_queue<P, vector<P>, greater<P>> pq;
    dist[src] = 0;
    pq.push({0, src});
    while (!pq.empty()) {
        P top = pq.top();
        pq.pop();
        work++;
        int d = top.first, u = top.second;
        if (d > dist[u]) continue;                         // outdated heap entry
        for (const auto& e : c.adj[u]) {
            work++;
            int nd = d + e.second;
            if (nd < dist[e.first]) {
                dist[e.first] = nd;
                parent[e.first] = u;
                pq.push({nd, e.first});
            }
        }
    }
}

// Path reconstruction with a STACK (parents point backwards: dst -> src)
vector<int> reconstruct_path(const vector<int>& parent, int src, int dst) {
    stack<int> st;
    for (int v = dst; v != -1; v = parent[v]) st.push(v);
    vector<int> path;
    while (!st.empty()) {
        path.push_back(st.top());
        st.pop();
    }
    if (path.empty() || path.front() != src) return {};    // unreachable
    return path;
}

int path_minutes(const City& c, const vector<int>& path) {
    int total = 0;
    for (size_t i = 1; i < path.size(); ++i)
        for (const auto& e : c.adj[path[i - 1]])
            if (e.first == path[i]) { total += e.second; break; }
    return total;
}

void print_path(const City& c, const vector<int>& path) {
    cout << "    ";
    for (size_t i = 0; i < path.size(); ++i) {
        cout << "(" << path[i] % c.W << "," << path[i] / c.W << ")";
        if (i + 1 < path.size()) cout << (((i + 1) % 8 == 0) ? "\n    -> " : " -> ");
    }
    cout << "\n";
}

void demo5_routing() {
    header("DEMO 5: AMBULANCE ROUTING — GRAPH + BFS (QUEUE) + DIJKSTRA + STACK");

    // ---- Part A: small city, show the actual route ----
    City small = make_city(10, 10, SEED);
    int hospital = small.id(0, 0);
    uint64_t dummy = 0;
    vector<int> hops, bpar, dist, dpar;
    bfs(small, hospital, hops, bpar, dummy);
    dijkstra_heap(small, hospital, dist, dpar, dummy);

    int patient = small.id(9, 9);
    if (dist[patient] == INF) {                            // fallback: farthest reachable
        patient = hospital;
        for (int v = 0; v < small.V(); ++v)
            if (dist[v] != INF && dist[v] > dist[patient]) patient = v;
    }
    auto bfs_path = reconstruct_path(bpar, hospital, patient);
    auto fast_path = reconstruct_path(dpar, hospital, patient);
    int bfs_min = path_minutes(small, bfs_path), fast_min = path_minutes(small, fast_path);

    cout << "  City 10x10 (" << small.V() << " intersections, " << small.edges << " open roads)\n";
    cout << "  Hospital (0,0) -> Patient (" << patient % small.W << "," << patient / small.W << ")\n\n";
    cout << "  BFS (fewest intersections): " << bfs_path.size() - 1 << " roads, " << bfs_min << " minutes\n";
    print_path(small, bfs_path);
    cout << "  Dijkstra (fastest route)  : " << fast_path.size() - 1 << " roads, " << fast_min << " minutes\n";
    print_path(small, fast_path);
    cout << "\n";
    check(fast_min == dist[patient], "Route time rebuilt from the stack equals Dijkstra distance");
    check(fast_min <= bfs_min, "Dijkstra route is never slower than the BFS route");

    // ---- Part B: doubling experiment ----
    cout << "\n  Doubling experiment (100 repetitions each):\n";
    TextTable table({"V", "E", "Array work", "x prev", "Heap work", "x prev", "Array (us)", "Heap (us)"},
                    {true, true, true, true, true, true, true, true});
    const pair<int, int> grids[] = {{8, 8}, {16, 8}, {16, 16}, {32, 16}};
    double prev_a = 0, prev_h = 0;
    bool same = true;
    for (auto g : grids) {
        City c = make_city(g.first, g.second, SEED + g.first * 100 + g.second);
        vector<int> d1, p1, d2, p2;
        uint64_t wa = 0, wh = 0;
        dijkstra_array(c, 0, d1, p1, wa);
        dijkstra_heap(c, 0, d2, p2, wh);
        if (d1 != d2) same = false;
        auto ta = measure([&]() { vector<int> d, p; uint64_t w = 0; dijkstra_array(c, 0, d, p, w); return w; });
        auto th = measure([&]() { vector<int> d, p; uint64_t w = 0; dijkstra_heap(c, 0, d, p, w); return w; });

        table.add({to_string(c.V()), to_string(c.edges), to_string(wa), prev_a > 0 ? fx(wa / prev_a) + "x" : "-",
                   to_string(wh), prev_h > 0 ? fx(wh / prev_h) + "x" : "-", fx(ta.mean_us), fx(th.mean_us)});
        prev_a = static_cast<double>(wa);
        prev_h = static_cast<double>(wh);
    }
    table.print();
    cout << "\n  Doubling V: array version ~x4 (O(V^2)), heap version ~x2 (O((V+E) log V)).\n\n";
    check(same, "Array-Dijkstra and Heap-Dijkstra give identical distances on every graph");
}

// =====================================================================
// MAIN MENU
// =====================================================================
void run_all() {
    demo1_record_lookup();
    demo2_bst_vs_avl();
    demo3_hybrid_index();
    demo4_triage();
    demo5_routing();
}

void summary() {
    cout << "\n" << string(78, '=') << "\n VERIFICATION SUMMARY: " << g_pass << " PASS, " << g_fail
         << " FAIL\n" << string(78, '=') << "\n";
}

int main(int argc, char** argv) {
    if (argc > 1 && string(argv[1]) == "all") {
        run_all();
        summary();
        return g_fail == 0 ? 0 : 1;
    }
    int choice = -1;
    while (choice != 0) {
        cout << "\n=============================================\n";
        cout << " EMERGENCY AMBULANCE DISPATCH — DSA BENCHMARK\n";
        cout << "=============================================\n";
        cout << "1. Demo 1: Patient Record Lookup (Array/BST/AVL/Hash)\n";
        cout << "2. Demo 2: Sequential MRN — BST vs AVL (doubling)\n";
        cout << "3. Demo 3: Improvement — Hybrid Index (Hash + AVL)\n";
        cout << "4. Demo 4: Call Triage — Queue vs Priority Queue\n";
        cout << "5. Demo 5: Ambulance Routing — Graph/BFS/Dijkstra/Stack\n";
        cout << "6. Run All Demos\n";
        cout << "0. Exit\n";
        cout << "Select option: ";
        if (!(cin >> choice)) break;

        switch (choice) {
            case 1: demo1_record_lookup(); break;
            case 2: demo2_bst_vs_avl(); break;
            case 3: demo3_hybrid_index(); break;
            case 4: demo4_triage(); break;
            case 5: demo5_routing(); break;
            case 6: run_all(); break;
            case 0: break;
            default: cout << "Invalid option.\n";
        }
        if (choice >= 1 && choice <= 6) summary();
    }
    return 0;
}
