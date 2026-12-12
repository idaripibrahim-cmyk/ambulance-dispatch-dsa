# Emergency Ambulance Dispatch System

**Final Term Project – Data Structure and Algorithm**

An emergency medical service has three time-critical tasks:

1. **Who is the patient?** Find the medical record (MRN) among thousands of records.
2. **Who goes first?** Order the waiting emergency calls so critical patients are served first.
3. **Which route is fastest?** Send the ambulance along the road with the shortest travel time.

This project solves all three in one C++17 program, compares the data structures that can solve each task, and verifies every Big-O claim with 100-repetition timing, operation counting and mathematical notation.

## Group Members

| No | Name | Student ID |
|----|------|------------|
| 1  |      |            |
| 2  |      |            |
| 3  |      |            |
| 4  |      |            |

## Demos

| Demo | Real-world task | Data structures | Key result |
|------|-----------------|-----------------|------------|
| 1 | Patient record lookup | Linear search, binary search, BST, AVL, hash table | Hash: 1.55 steps per query vs 5,175 for linear search |
| 2 | MRNs issued in increasing order | Ordinary BST vs AVL tree | BST work ×2.00 per doubling (O(n)), AVL +1.00 (O(log n)) |
| 3 | **Proposed improvement: Hybrid Index** | Hash table + AVL tree | O(1) exact lookup **and** O(log n + k) range lookup |
| 4 | Emergency call triage | Queue (FIFO) vs priority queue (min-heap) | Critical patient wait: 1.11 → 0.01 minutes |
| 5 | Ambulance routing | Graph, BFS (queue), Dijkstra (array vs heap), stack | Dijkstra route 44% faster than BFS; heap ×2 vs array ×4 per doubling |

## How to Run

### Local (g++ or clang++)

```bash
g++ -std=c++17 -O2 -Wall -Wextra -o ambulance src/ambulance_dispatch.cpp
./ambulance        # interactive menu (1-6, 0 = exit)
./ambulance all    # run every demo once and print the summary
```

### Online (OneCompiler)

1. Open <https://onecompiler.com/cpp> and paste `src/ambulance_dispatch.cpp`.
2. In the **STDIN** box enter `6` and `0` on separate lines.
3. Press **Run**. The output ends with `VERIFICATION SUMMARY: 20 PASS, 0 FAIL`.

## Method

- **100 repetitions:** every timing runs 100 times after one warm-up run; mean and median are reported in microseconds.
- **Operation counting:** every algorithm counts its own primary steps, which are compared with the theoretical formula.
- **Doubling test:** if T(n) = c·nᵏ then T(2n)/T(n) = 2ᵏ, so a ratio of 2 means O(n), 4 means O(n²), and +1 step means O(log n).
- **20 automatic checks:** the program prints `[PASS]`/`[FAIL]` for correctness (all structures agree, AVL is balanced, both Dijkstra versions give identical distances, and so on).
- **Portable results:** the program uses its own random-range function and Fisher–Yates shuffle (the C++ standard library's `uniform_int_distribution` and `shuffle` differ between GCC and Clang), so every work count is identical on every compiler. Times depend on the machine.

## Verified Complexity

| Algorithm | Big-O | Predicted per doubling | Measured |
|-----------|-------|------------------------|----------|
| BST, sorted input | O(n) | × 2 | × 2.00 |
| AVL tree | O(log n) | + 1 step | + 0.99 to 1.00 |
| Dijkstra, array | O(V²) | × 4 | × 3.91 to 3.97 |
| Dijkstra, heap | O((V+E) log V) | × 2 heap operations | × 2.03 to 2.09 |

## Repository Structure

```text
src/ambulance_dispatch.cpp        Complete program (single file, standard C++17)
results/output_mac_clang_O2.txt   Full output of ./ambulance all (Apple M4, clang -O2)
```

## Use of AI

As instructed in the course, an AI assistant (Claude) was asked for ideas to improve on BST/AVL (the Hybrid Index came from this step) and to count the operations of each algorithm by hand. Every suggestion was then tested in code and verified by the 20 automatic checks.

## References

- Adelson-Velsky, G. M., & Landis, E. M. (1962). An algorithm for the organization of information.
- Cormen, T. H., Leiserson, C. E., Rivest, R. L., & Stein, C. (2022). *Introduction to Algorithms* (4th ed.). MIT Press.
- Dijkstra, E. W. (1959). A note on two problems in connexion with graphs. *Numerische Mathematik*, 1, 269–271.
- Knuth, D. E. (1998). *The Art of Computer Programming, Vol. 3: Sorting and Searching* (2nd ed.). Addison-Wesley.
