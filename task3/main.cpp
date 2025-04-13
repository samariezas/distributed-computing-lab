#include <cassert>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>
#include <random>
#include <omp.h>

struct execution_result {
    size_t length;
    double time;

    execution_result(size_t length, double time) : length(length), time(time) { }
};

execution_result lcs(const std::string &s1, const std::string &s2) {
    double start, end;
    size_t m = s1.size();
    size_t n = s2.size();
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

        dp3[0] = 0;
        for (size_t diag_offset = 0; diag_offset < diag_size; diag_offset++) {
            size_t x = x_pos - diag_offset;
            size_t y = y_pos + diag_offset;
            bool char_matches = s1[x - 1] == s2[y - 1];
            if (char_matches) {
                dp3[x] = dp1[x - 1] + 1;
            } else {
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

execution_result lcs_serial(const std::string &s1, const std::string &s2) {
    size_t m = s1.size();
    size_t n = s2.size();

    std::vector<size_t> dp1(n + 1, 0), dp2(n + 1, 0);

    double start, end;
    start = omp_get_wtime();
    for (size_t i = 1; i <= m; ++i) {
        for (size_t j = 1; j <= n; ++j) {
            if (s1[i - 1] == s2[j - 1]) {
                dp2[j] = dp1[j - 1] + 1;
            } else {
                dp2[j] = std::max(dp1[j], dp2[j - 1]);
            }
        }
        std::swap(dp1, dp2);
    }
    end = omp_get_wtime();

    return execution_result(dp1[n], end - start);
}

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

int main() {
    const size_t SEED = 1234;
    const size_t UNIQUE_CHAR_COUNT = 6;
    const size_t STRING_LENGTH = 20000;

    std::mt19937 rng(SEED);
    std::uniform_int_distribution<size_t> size_dist(100, 20000);
    while (true) {
        size_t len1 = size_dist(rng);
        size_t len2 = size_dist(rng);
        std::string s1 = generate_string(rng, UNIQUE_CHAR_COUNT, len1);
        std::string s2 = generate_string(rng, UNIQUE_CHAR_COUNT, len2);
        if (s1.length() < s2.length()) std::swap(s1, s2);
        auto result1 = lcs(s1, s2);
        auto result2 = lcs_serial(s1, s2);
        std::cout << s1.length() << ' ' << s2.length() << ' ' << result1.length << ' ' << result2.length << ' ' << std::setprecision(4) << result1.time << ' ' << result2.time << std::endl;
        if (result1.length != result2.length) {
            auto result = lcs(s1, s2);
            auto result2 = lcs_serial(s1, s2);
            std::cout << s1 << std::endl;
            std::cout << s2 << std::endl;
            return 1;
        }
    }

    // std::cout << 
    //     "len = " << result.length <<
    //     ", time = " << std::setprecision(3) << result.time <<
    //     std::endl;
}
