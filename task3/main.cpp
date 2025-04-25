#include <algorithm>
#include <cassert>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <random>
#include <array>
#include <omp.h>

char *rotate(int *argc, char ***argv, const char *msg) {
    if (*argc == 0) {
        if (msg) std::cerr << msg << std::endl;
        else std::cerr << "Missing argument" << std::endl;
        std::exit(1);
    }
    char *retval = **argv;
    (*argc)--;
    (*argv)++;
    return retval;
}

struct execution_result {
    size_t length;
    double time;

    execution_result(size_t length, double time) : length(length), time(time) { }
};

class ArenaHandle;
class ArenaMemoryAllocator {
private:
    const size_t total_size;
    size_t currently_allocated;
    std::unique_ptr<uint8_t[]> memory;
    bool active;

public:
    ArenaMemoryAllocator(size_t memory_size) : 
        total_size(memory_size),
        currently_allocated(0),
        memory(std::make_unique<uint8_t[]>(memory_size)),
        active(false) { }

    void activate() {
        assert(active == false);
        active = true;
    }

    void deactivate() {
        currently_allocated = 0;
        assert(active == true);
        active = false;
    }

    void *allocate(size_t count) {
        void *return_pointer = memory.get() + currently_allocated;
        assert(active);
        currently_allocated += count;
        assert(currently_allocated <= total_size);
        return return_pointer;
    }
};

class ArenaHandle {
private:
    ArenaMemoryAllocator &alloc;
public:
    ArenaHandle(ArenaMemoryAllocator &alloc) : alloc(alloc) { alloc.activate(); }
    ~ArenaHandle() {
        alloc.deactivate();
    }
    void *allocate(size_t count) { return alloc.allocate(count); }
};

#ifdef DEBUG_MODE
enum class TracebackDirection {
    Unknown = 0,
    First,
    Second,
    Both
};

struct TracebackCharacter {
    bool taken;
    char character;

    void write_to_stdout() {
        if (taken) {
            std::cout << "\x1B[32m" << character << "\033[0m";
        } else {
            std::cout << character;
        }
    }
};
#endif // DEBUG_MODE

class LcsSolver {
protected:
#ifdef DEBUG_MODE
    std::string tr1, tr2;
    size_t m, n;
    std::optional<std::vector<TracebackDirection>> traceback = std::nullopt;
    void setup_traceback(const std::string &s1, const std::string &s2) {
        assert(!traceback.has_value());
        tr1 = s1;
        tr2 = s2;
        this->m = tr1.size();
        this->n = tr2.size();
        traceback = std::make_optional(std::vector<TracebackDirection>(n*m, TracebackDirection::Unknown));
    }

    TracebackDirection get_traceback(size_t x, size_t y) {
        size_t idx = x*n + y;
        assert(0 <= x && x < m);
        assert(0 <= y && y < n);
        assert(traceback.has_value());
        auto &traceback_inner = traceback.value();
        // assert(traceback_inner.at(idx) != TracebackDirection::Unknown);
        return traceback_inner[idx];
    }

    void set_traceback(size_t x, size_t y, TracebackDirection dir) {
        size_t idx = x*n + y;
        assert(0 <= x && x < m);
        assert(0 <= y && y < n);
        assert(traceback.has_value());
        auto &traceback_inner = traceback.value();
        assert(traceback_inner.at(idx) == TracebackDirection::Unknown);
        traceback_inner[idx] = dir;
    }
#endif // DEBUG_MODE
    ArenaMemoryAllocator &alloc;
    LcsSolver(ArenaMemoryAllocator &alloc) : alloc(alloc) { }
public:
#ifdef DEBUG_MODE
    std::pair<std::vector<TracebackCharacter>, std::vector<TracebackCharacter>> get_traceback() {
        char c;
        for (size_t i = 0; i < m; i++) {
            for (size_t j = 0; j < m; j++) {
                switch (get_traceback(i, j)) {
                case TracebackDirection::Unknown:
                    c = 'U';
                    break;
                case TracebackDirection::First:
                    c = 'F';
                    break;
                case TracebackDirection::Second:
                    c = 'S';
                    break;
                case TracebackDirection::Both:
                    c = 'B';
                    break;
                }
                // std::cout << c << ' ';
            }
            // std::cout << '\n';
        }
        assert(traceback.has_value());
        std::vector<TracebackCharacter> ret1, ret2;
        size_t xpos = tr1.size(), ypos = tr2.size();
        auto p1 = [&](bool take) {
            ret1.push_back(TracebackCharacter {
                .taken = take,
                .character = tr1[--xpos],
            });
        };
        auto p2 = [&](bool take) {
            ret2.push_back(TracebackCharacter {
                .taken = take,
                .character = tr2[--ypos],
            });
        };
        while (xpos > 0 && ypos > 0) {
            TracebackDirection dir = get_traceback(xpos - 1, ypos - 1);
            switch (dir) {
            case TracebackDirection::First: {
                p1(false);
            }; break;
            case TracebackDirection::Second: {
                p2(false);
            }; break;
            case TracebackDirection::Both: {
                p1(true);
                p2(true);
            }; break;
            case TracebackDirection::Unknown: assert(false);
            }
        }
        while(xpos) p1(false);
        while(ypos) p2(false);
        std::reverse(ret1.begin(), ret1.end());
        std::reverse(ret2.begin(), ret2.end());
        traceback.reset();
        return {ret1, ret2};
    }
#endif // DEBUG_MODE
    virtual ~LcsSolver() = default;
    virtual execution_result solve(const std::string&, const std::string&) = 0;
};

#ifdef DEBUG_MODE
#define SETUP_TRACEBACK(S1, S2) setup_traceback((s1), (s2))
#define SET_TRACEBACK(I, J, V) set_traceback((I), (J), (V))
#else // DEBUG_MODE
#define SETUP_TRACEBACK(S1, S2)
#define SET_TRACEBACK(I, J, V)
#endif // DEBUG_MODE

class SerialLcsSolver : public LcsSolver {
private:
public:
    SerialLcsSolver(ArenaMemoryAllocator &alloc) : LcsSolver(alloc) { }
    execution_result solve(const std::string &s1, const std::string &s2) override {
        auto alloc_handle = ArenaHandle(alloc);
        size_t m = s1.size();
        size_t n = s2.size();
        SETUP_TRACEBACK(s1, s2);

        // std::vector<size_t> dp1(n + 1, 0), dp2(n + 1, 0);
        size_t *dp1 = (size_t*)alloc_handle.allocate(sizeof(size_t) * (n+1));
        size_t *dp2 = (size_t*)alloc_handle.allocate(sizeof(size_t) * (n+1));

        double start, end;
        start = omp_get_wtime();
        for (size_t i = 0; i < n+1; i++) dp1[i] = dp2[i] = 0;
        for (size_t i = 1; i <= m; i++) {
            for (size_t j = 1; j <= n; j++) {
                if (s1[i - 1] == s2[j - 1]) {
                    dp2[j] = dp1[j - 1] + 1;
                    SET_TRACEBACK(i-1, j-1, TracebackDirection::Both);
                } else {
                    if (dp1[j] > dp2[j - 1]) {
                        SET_TRACEBACK(i-1, j-1, TracebackDirection::First);
                    } else {
                        SET_TRACEBACK(i-1, j-1, TracebackDirection::Second);
                    }
                    dp2[j] = std::max(dp1[j], dp2[j - 1]);
                }
            }
            std::swap(dp1, dp2);
        }
        end = omp_get_wtime();

        return execution_result(dp1[n], end - start);
    }
};

class ParallelLcsSolver : public LcsSolver {
private:
    size_t thread_count;
    size_t batch_size;

public:
    ParallelLcsSolver(ArenaMemoryAllocator &alloc, size_t thread_count, size_t batch_size) :
        LcsSolver(alloc), thread_count(thread_count), batch_size(batch_size) { }
    execution_result solve(const std::string &s1, const std::string &s2) override {
        auto alloc_handle = ArenaHandle(alloc);
        const size_t m = s1.size();
        const size_t n = s2.size();
        SETUP_TRACEBACK(s1, s2);
        
        size_t m_block_count = (m / batch_size) + (m % batch_size == 0 ? 0 : 1);
        size_t n_block_count = (n / batch_size) + (n % batch_size == 0 ? 0 : 1);

        size_t max_allowed_threads = std::min(m_block_count, n_block_count);
        assert(max_allowed_threads >= thread_count);
        // thread_count = std::min(max_allowed_threads, thread_count);
        size_t dim_size = batch_size * thread_count;
        size_t dim_pow;
        for (dim_pow = 1; dim_pow < dim_size; dim_pow <<= 1)
            ;
        const size_t dp_size = dim_size*(n+1);
        // const size_t dp_size = (n+1)*(m+1);
        // std::vector<size_t> dp((n+1)*(m+1), 0);
        // std::vector<std::vector<size_t>> dp(n+1, std::vector<size_t>(m+1, 0));
        size_t *dp = (size_t*)alloc_handle.allocate(sizeof(size_t) * dp_size);
        size_t dim_mask = dim_pow - 1;
        size_t final_block_thread_idx = (m_block_count - 1) % thread_count;
        size_t total_stripes = (m_block_count / thread_count) + (m_block_count % thread_count == 0 ? 0 : 1);
        size_t total_iterations = total_stripes * n_block_count + final_block_thread_idx;
        // std::cout << "Final thread: " << final_block_thread_idx << std::endl;
        // std::cout << "Threads: " << thread_count << "\nM block count: "  << m_block_count << "\nN block count: " << n_block_count << std::endl;
        // std::cout << "Total it: " << total_iterations << std::endl;

        double start, end;
        size_t total_wasted = 0;
        start = omp_get_wtime();
// #define DP(I, J) (dp.at((I-1)*(n) + ((J-1) & (dim_mask))))
// #define DP(I, J) (dp.at((I-1) + ((J-1)&dim_mask)*m))
// #define DP(I, J) (dp[(I-1) + ((J-1)&(dim_mask))*m])
// #define DP(I, J) (dp[(I-1) + (J-1)*m])
#define DP(I, J) (dp[(I) + ((J) & dim_mask)*(m+1)])
// #define DP(I, J) (dp[I][J])
#pragma omp parallel num_threads(thread_count)
        {
            #pragma omp for nowait
            for (size_t i = 0; i <= m; i++) {
                DP(i, 0) = 0;
            }
            #pragma omp for nowait
            for (size_t j = 1; j <= n; j++) {
                DP(0, j) = 0;
            }
            size_t thread_idx = omp_get_thread_num();
            for (size_t it_idx = 0; it_idx < total_iterations; it_idx++) {
                if (it_idx >= thread_idx) {
                    size_t idx_offset = (it_idx - thread_idx);
                    size_t block_i = idx_offset % m_block_count;
                    size_t block_j = (idx_offset / m_block_count) * thread_count + thread_idx;
                    if (block_j < n_block_count) {
                        size_t i_start = block_i * batch_size + 1;
                        size_t i_end = std::min((block_i + 1) * batch_size, m);
                        size_t j_start = block_j * batch_size + 1;
                        size_t j_end = std::min((block_j + 1) * batch_size, n);
                        for (size_t j = j_start; j <= j_end; j++) {
                            for (size_t i = i_start; i <= i_end; i++) {
                                if (s1[i - 1] == s2[j - 1]) {
                                    DP(i, j) = DP(i-1, j-1) + 1;
                                    SET_TRACEBACK(i-1, j-1, TracebackDirection::Both);
                                } else {
                                    if (DP(i-1, j) > DP(i, j-1)) {
                                        SET_TRACEBACK(i-1, j-1, TracebackDirection::First);
                                    } else {
                                        SET_TRACEBACK(i-1, j-1, TracebackDirection::Second);
                                    }
                                    DP(i, j) = std::max(DP(i-1, j), DP(i, j-1));
                                }
                            }
                        }
                    }
                }
                #pragma omp barrier
            }
        }
        end = omp_get_wtime();
        return execution_result(DP(m, n), end - start);
#undef DP
#undef thread_count
#undef batch_size
    }
};

template <class Generator>
std::string generate_string(Generator &rng, size_t unique_char_count, size_t length) {
    std::uniform_int_distribution<uint8_t> distribution(0, unique_char_count-1);
    std::string result;
    result.resize(length);
    for (size_t i = 0; i < length; i++) {
        result[i] = 'A' + distribution(rng);
    }
    return result;
}

size_t safe_stoul(const char *str) {
    size_t len = std::strlen(str);
    size_t len_parsed = 0;
    size_t retval = std::stoul(str, &len_parsed);
    if (len_parsed == 0 || len_parsed != len) {
        std::cerr << "Could not parse integer from '" << str << "'\n";
        exit(1);
    }
    return retval;
}

#ifdef DEBUG_MODE
int main(int argc, char **argv) {
    ArenaMemoryAllocator alloc(16*1024*1024);
    rotate(&argc, &argv, NULL);
    std::string s1 = std::string(rotate(&argc, &argv, "Could not read string 1"));
    std::string s2 = std::string(rotate(&argc, &argv, "Could not read string 2"));
    std::unique_ptr<LcsSolver> solver1 = std::make_unique<SerialLcsSolver>(alloc);
    std::unique_ptr<LcsSolver> solver2 = std::make_unique<ParallelLcsSolver>(alloc, 4, 2);
    auto sol1 = solver1->solve(s1, s2);
    auto sol2 = solver2->solve(s1, s2);
    {
        std::cout << "Serial Len = " << sol1.length << std::endl;
        auto [trace1, trace2] = solver1->get_traceback();
        for (auto &t : trace1) {
            t.write_to_stdout();
        }
        std::cout << std::endl;
        for (auto &t : trace2) {
            t.write_to_stdout();
        }
        std::cout << std::endl;
    }
    {
        std::cout << "Parallel Len = " << sol2.length << std::endl;
        auto [trace1, trace2] = solver2->get_traceback();
        for (auto &t : trace1) {
            t.write_to_stdout();
        }
        std::cout << std::endl;
        for (auto &t : trace2) {
            t.write_to_stdout();
        }
        std::cout << std::endl;
    }
}
#else // DEBUG_MODE
int main(int argc, char **argv) {
    rotate(&argc, &argv, NULL);
    const size_t SEED = 1234;
    const size_t UNIQUE_CHAR_COUNT = 8;

    const size_t string_length = safe_stoul(rotate(&argc, &argv, "Missing string length argument"));
    const size_t thread_count = safe_stoul(rotate(&argc, &argv, "Missing thread count argument"));
    const size_t batch_size = safe_stoul(rotate(&argc, &argv, "Missing batch size argument"));
    const size_t expected_memory_usage = 2 * sizeof(size_t) * thread_count * batch_size * (string_length+1);
    // const size_t expected_memory_usage = 2 * sizeof(size_t) * (string_length+1) * (string_length+1);
    ArenaMemoryAllocator alloc(expected_memory_usage);

    std::mt19937 rng(SEED);
    std::unique_ptr<LcsSolver> solver1 = std::make_unique<SerialLcsSolver>(alloc);
    std::unique_ptr<LcsSolver> solver2 = std::make_unique<ParallelLcsSolver>(alloc, thread_count, batch_size);
    std::vector<std::pair<std::string, std::string>> V;
    for (size_t i = 0; i < 5; i++) {
        std::string s1 = generate_string(rng, UNIQUE_CHAR_COUNT, string_length);
        std::string s2 = generate_string(rng, UNIQUE_CHAR_COUNT, string_length);
        V.push_back({std::move(s1), std::move(s2)});
    }
    for (auto &[s1, s2] : V) {
        auto result1 = solver1->solve(s1, s2);
        auto result2 = solver2->solve(s1, s2);
        double speedup1 = result1.time / result2.time;
        std::cout <<
            "S1=" << std::setprecision(3) << std::fixed << speedup1 <<
            ' ' << std::setw(7) << s1.length() <<
            ' ' << std::setw(7) << s2.length() << 
            ' ' << std::setw(7) << result1.length << 
            ' ' << std::setw(7) << result2.length << 
            ' ' << std::fixed << std::setprecision(4) << result1.time <<
            ' ' << std::fixed << std::setprecision(4) << result2.time << std::endl;
        if (result1.length != result2.length) {
            std::cout << s1 << std::endl;
            std::cout << s2 << std::endl;
            return 1;
        }
    }
}
#endif // DEBUG_MODE
