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

    std::vector<size_t> dp1(n + 1, 0), dp2(n + 1, 0);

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
    std::string s1 = generate_string(rng, UNIQUE_CHAR_COUNT, STRING_LENGTH);
    std::string s2 = generate_string(rng, UNIQUE_CHAR_COUNT, STRING_LENGTH);
    auto result = lcs(s1, s2);
    std::cout << 
        "len = " << result.length <<
        ", time = " << std::setprecision(3) << result.time <<
        std::endl;
}
