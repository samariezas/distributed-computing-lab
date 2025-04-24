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

#define DEBUG_MODE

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
    size_t m, n;
    std::optional<std::vector<TracebackDirection>> traceback = std::nullopt;
    void setup_traceback(size_t m, size_t n) {
        assert(!traceback.has_value());
        this->m = m;
        this->n = n;
        traceback = std::make_optional(std::vector<TracebackDirection>(n*m, TracebackDirection::Unknown));
    }

    TracebackDirection get_traceback(size_t x, size_t y) {
        size_t idx = x*n + y;
        assert(0 <= x && x < m);
        assert(0 <= y && y < n);
        assert(traceback.has_value());
        auto &traceback_inner = traceback.value();
        assert(traceback_inner.at(idx) != TracebackDirection::Unknown);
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
public:
#ifdef DEBUG_MODE
    std::pair<std::vector<TracebackCharacter>, std::vector<TracebackCharacter>> get_traceback(const std::string &s1, const std::string &s2) {
        assert(traceback.has_value());
        std::vector<TracebackCharacter> ret1;
        std::vector<TracebackCharacter> ret2;
        size_t xpos = s1.size();
        size_t ypos = s2.size();
        while (xpos > 0 && ypos > 0) {
            TracebackDirection dir = get_traceback(xpos - 1, ypos - 1);
            switch (dir) {
            case TracebackDirection::First: {
                ret1.push_back(TracebackCharacter {
                    .taken = false,
                    .character = s1[--xpos],
                });
            }; break;
            case TracebackDirection::Second: {
                ret2.push_back(TracebackCharacter {
                    .taken = false,
                    .character = s2[--ypos],
                });
            }; break;
            case TracebackDirection::Both: {
                ret1.push_back(TracebackCharacter {
                    .taken = true,
                    .character = s1[--xpos],
                });
                ret2.push_back(TracebackCharacter {
                    .taken = true,
                    .character = s2[--ypos],
                });
            }; break;
            case TracebackDirection::Unknown: assert(false);
            }
        }
        while(xpos) {
            ret1.push_back(TracebackCharacter {
                .taken = false,
                .character = s1[--xpos],
            });
        }
        while(ypos) {
            ret2.push_back(TracebackCharacter {
                .taken = false,
                .character = s2[--ypos],
            });
        }
        std::reverse(ret1.begin(), ret1.end());
        std::reverse(ret2.begin(), ret2.end());
        traceback.reset();
        return {ret1, ret2};
    }
#endif // DEBUG_MODE
    virtual ~LcsSolver() = default;
    virtual execution_result solve(const std::string&, const std::string&) = 0;
};

class SerialLcsSolver : public LcsSolver {
private:
public:
    SerialLcsSolver() = default;
    execution_result solve(const std::string &s1, const std::string &s2) override {
        size_t m = s1.size();
        size_t n = s2.size();
        setup_traceback(m, n);

        std::vector<size_t> dp1(n + 1, 0), dp2(n + 1, 0);

        double start, end;
        start = omp_get_wtime();
        for (size_t i = 1; i <= m; ++i) {
            for (size_t j = 1; j <= n; ++j) {
                if (s1[i - 1] == s2[j - 1]) {
                    dp2[j] = dp1[j - 1] + 1;
                    set_traceback(i-1, j-1, TracebackDirection::Both);
                } else {
                    if (dp1[j] > dp2[j - 1]) {
                        set_traceback(i-1, j-1, TracebackDirection::First);
                    } else {
                        set_traceback(i-1, j-1, TracebackDirection::Second);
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

    execution_result _solve(const std::string &s1, const std::string &s2) {
        double start, end;
        size_t m = s1.size();
        size_t n = s2.size();
        setup_traceback(m, n);
        size_t dp_size = std::max(m, n) + 3;
        assert(s1.size() >= s2.size());

        std::vector<size_t> dp1(dp_size, 0),
                            dp2(dp_size, 0),
                            dp3(dp_size, 0);

        start = omp_get_wtime();
        for (size_t diag_idx = 1; diag_idx <= (n + m - 1); diag_idx++) {
            size_t x_pos = std::min(diag_idx, m);
            size_t y_pos = std::max((ssize_t)diag_idx - (ssize_t)m + 1, (ssize_t)1);
            size_t diag_size = std::min(x_pos, n - y_pos + 1);

            #pragma omp parallel for schedule(static, this->batch_size) num_threads(this->thread_count)
            for (size_t diag_offset = 0; diag_offset < diag_size; diag_offset++) {
                size_t x = x_pos - diag_offset;
                size_t y = y_pos + diag_offset;
                bool char_matches = s1[x - 1] == s2[y - 1];
                if (char_matches) {
                    set_traceback(x-1, y-1, TracebackDirection::Both);
                    dp3[x] = dp1[x - 1] + 1;
                } else {
                    if (dp2[x - 1] > dp2[x]) {
                        set_traceback(x-1, y-1, TracebackDirection::First);
                    } else {
                        set_traceback(x-1, y-1, TracebackDirection::Second);
                    }
                    dp3[x] = std::max(
                        dp2[x - 1],
                        dp2[x]
                    );
                }
            }

            std::swap(dp1, dp2);
            std::swap(dp2, dp3);
        }
        end = omp_get_wtime();
        return execution_result(dp2[m], end - start);
    }
public:
    ParallelLcsSolver(size_t thread_count, size_t batch_size) : thread_count(thread_count), batch_size(batch_size) { }
    execution_result solve(const std::string &s1, const std::string &s2) override {
        if (s1.size() >= s2.size()) {
            return _solve(s1, s2);
        } else {
            return _solve(s2, s1);
        }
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
    rotate(&argc, &argv, NULL);
    std::string s1 = std::string(rotate(&argc, &argv, "Could not read string 1"));
    std::string s2 = std::string(rotate(&argc, &argv, "Could not read string 2"));
    {
        std::unique_ptr<LcsSolver> solver = std::make_unique<SerialLcsSolver>();
        auto sol = solver->solve(s1, s2);
        std::cout << "Serial Len = " << sol.length << std::endl;
        auto [trace1, trace2] = solver->get_traceback(s1, s2);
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
        std::unique_ptr<LcsSolver> solver = std::make_unique<ParallelLcsSolver>(8, 256);
        auto sol = solver->solve(s1, s2);
        std::cout << "Parallel Len = " << sol.length << std::endl;
        auto [trace1, trace2] = solver->get_traceback(s1, s2);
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

    std::mt19937 rng(SEED);
    std::unique_ptr<LcsSolver> solver1 = std::make_unique<SerialLcsSolver>();
    std::unique_ptr<LcsSolver> solver2 = std::make_unique<ParallelLcsSolver>(thread_count, batch_size);
    std::string s1 = generate_string(rng, UNIQUE_CHAR_COUNT, string_length);
    std::string s2 = generate_string(rng, UNIQUE_CHAR_COUNT, string_length);
    for (size_t i = 0; i < 5; i++) {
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
