#include <iostream>
#include <string>
#include <vector>

size_t lcs(const std::string &s1, const std::string &s2) {
    size_t m = s1.size();
    size_t n = s2.size();

    std::vector<size_t> dp1(n + 1, 0), dp2(n + 1, 0);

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

    return dp1[n];
}

int main() {
    std::string s1 = "AGGTAB";
    std::string s2 = "GXTXAYB";
    std::cout << lcs(s1, s2) << std::endl;
}
