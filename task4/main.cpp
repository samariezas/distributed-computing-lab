#include <algorithm>
#include <cassert>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <random>
#include <array>
#include <mpi.h>

#ifdef DEBUG_MODE
#define DEBUG_PRINT(x) do { std::cout << x; } while(0)
#else
#define DEBUG_PRINT(x)
#endif

static_assert(sizeof(size_t) == sizeof(unsigned long));
#define MPI_SIZE_T MPI_UNSIGNED_LONG

class MpiSinglePrinter {
    std::ostream *inner;

public:
    MpiSinglePrinter() : inner(nullptr) { }
    MpiSinglePrinter(std::ostream &inner) : inner(&inner) { }

    template <typename T>
    MpiSinglePrinter& operator<<(const T &value) {
        if (inner != nullptr) {
            *inner << value;
        }
        return *this;
    }

    MpiSinglePrinter& operator<<(std::ostream& (*manip)(std::ostream&)) {
        if (inner != nullptr) {
            *inner << manip;
        }
        return *this;
    }

    MpiSinglePrinter& flush() {
        if (inner != nullptr) {
            inner->flush();
        }
        return *this;
    }
};

enum class MpiMessageTag {
    Row,
    Solution,
    TracebackSize,
    Traceback,
};

MpiSinglePrinter mpicout;
MpiSinglePrinter mpicerr;

char *rotate(int *argc, char ***argv, const char *msg) {
    if (*argc == 0) {
        if (msg) mpicerr << msg << std::endl;
        else mpicerr << "Missing argument" << std::endl;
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
    std::optional<std::vector<size_t>> dp = std::nullopt;
    std::optional<std::vector<TracebackDirection>> traceback = std::nullopt;
    virtual void setup_traceback(const std::string &s1, const std::string &s2) {
        assert(!traceback.has_value());
        tr1 = s1;
        tr2 = s2;
        this->m = tr1.size();
        this->n = tr2.size();
        traceback = std::make_optional(std::vector<TracebackDirection>(n*m, TracebackDirection::Unknown));
        dp = std::make_optional(std::vector<size_t>(n*m, std::numeric_limits<size_t>::max()));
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

    virtual void set_traceback(size_t x, size_t y, TracebackDirection dir) {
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
    size_t& get_dp(size_t x, size_t y) {
        assert(this->dp.has_value());
        assert(x > 0 && x <= m);
        assert(y > 0 && y <= n);
        x--; y--;
        size_t idx = x*n + y;
        return this->dp.value().at(idx);
    }

    void print_dp_arr(void) {
        for (size_t i = 0; i < m; i++) {
            for (size_t j = 0; j < n; j++) {
                mpicout << std::setw(2) << get_dp(i+1, j+1) << ' ';
            }
            mpicout << std::endl;
        }
    }

    void print_traceback_arr(void) {
        for (size_t i = 0; i < m; i++) {
            for (size_t j = 0; j < n; j++) {
                char c;
                switch (get_traceback(i, j)) {
                case TracebackDirection::Unknown:
                    c = '-';
                    break;
                case TracebackDirection::First:
                    c = 'U';
                    break;
                case TracebackDirection::Second:
                    c = 'L';
                    break;
                case TracebackDirection::Both:
                    c = 'B';
                    break;
                default: assert(false);
                }
                mpicout << std::setw(2) << c << ' ';
            }
            mpicout << std::endl;
        }
    }

    std::pair<std::vector<TracebackCharacter>, std::vector<TracebackCharacter>> get_traceback() {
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
#define SETUP_TRACEBACK(S1, S2) do { setup_traceback((s1), (s2)); } while(0)
#define SET_TRACEBACK(I, J, V) do { set_traceback((I), (J), (V)); } while(0)
#define SET_DP(I, J, V) do { get_dp((I), (J)) = (V); } while(0)
#else // DEBUG_MODE
#define SETUP_TRACEBACK(S1, S2)
#define SET_TRACEBACK(I, J, V)
#define SET_DP(I, J, V)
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

        size_t *dp1 = (size_t*)alloc_handle.allocate(sizeof(size_t) * (m+1));
        size_t *dp2 = (size_t*)alloc_handle.allocate(sizeof(size_t) * (n+1));

        double start, end;
        start = MPI_Wtime();
        for (size_t i = 0; i < m+1; i++) dp1[i] = 0;
        for (size_t i = 0; i < n+1; i++) dp2[i] = 0;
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
                SET_DP(i, j, dp2[j]);
            }
            std::swap(dp1, dp2);
        }
        end = MPI_Wtime();

        return execution_result(dp1[n], end - start);
    }
};

class ParallelLcsSolver : public LcsSolver {
private:
    int process_count;
    size_t batch_size;
    int thread_idx;

#ifdef DEBUG_MODE
    typedef std::tuple<size_t, size_t, TracebackDirection> TracebackBufferElem_t;
    std::vector<TracebackBufferElem_t> traceback_vec;
    void setup_traceback(const std::string &s1, const std::string &s2) override {
        traceback_vec.reserve(std::max(s1.size(), s2.size()));
        LcsSolver::setup_traceback(s1, s2);
    }

    virtual void set_traceback(size_t x, size_t y, TracebackDirection dir) override {
        traceback_vec.push_back({x, y, dir});
    }

    void sync_traceback() {
        if (thread_idx == 0) {
            std::vector<TracebackBufferElem_t> buf;
            size_t size = traceback_vec.size();
            MPI_Status status;
            for (int i = 0; i < process_count - 1; i++) {
                MPI_Recv(&size, 1, MPI_SIZE_T, MPI_ANY_SOURCE, (int)MpiMessageTag::TracebackSize, MPI_COMM_WORLD, &status);
                buf.resize(size);
                MPI_Recv(buf.data(), size*sizeof(TracebackBufferElem_t), MPI_BYTE, status.MPI_SOURCE, (int)MpiMessageTag::Traceback, MPI_COMM_WORLD, &status);
                traceback_vec.insert(traceback_vec.end(), buf.begin(), buf.end());
            }
            for (auto &[i, j, dir] : traceback_vec) {
                LcsSolver::set_traceback(i, j, dir);
            }
        } else {
            size_t size = traceback_vec.size();
            MPI_Send(&size, 1, MPI_SIZE_T, 0, (int)MpiMessageTag::TracebackSize, MPI_COMM_WORLD);
            MPI_Send(traceback_vec.data(), size*sizeof(TracebackBufferElem_t), MPI_BYTE, 0, (int)MpiMessageTag::Traceback, MPI_COMM_WORLD);
        }
    }
#endif // DEBUG_MODE

    void solve_inner(const std::string &s1, const std::string &s2) {
        MPI_Status status;
        auto alloc_handle = ArenaHandle(alloc);
        const size_t m = s1.size();
        const size_t n = s2.size();
        SETUP_TRACEBACK(s1, s2);
        
        size_t m_block_count = (m / batch_size) + (m % batch_size == 0 ? 0 : 1);
        size_t n_block_count = (n / batch_size) + (n % batch_size == 0 ? 0 : 1);

        size_t max_allowed_threads = std::min(m_block_count, n_block_count);
        assert(max_allowed_threads >= process_count);
        size_t dim_size = (batch_size + 1);
        size_t dim_pow;
        for (dim_pow = 1; dim_pow < dim_size; dim_pow <<= 1)
            ;
        const size_t dp_size = dim_pow*(n+1);
        size_t *dp = (size_t*)alloc_handle.allocate(sizeof(size_t) * dp_size);
        size_t dim_mask = dim_pow - 1;
        size_t final_block_thread_idx = (m_block_count - 1) % process_count;
        size_t total_stripes = (m_block_count / process_count) + (m_block_count % process_count == 0 ? 0 : 1);
        size_t total_iterations = total_stripes * n_block_count + final_block_thread_idx;
        int prev_thread_idx = (thread_idx > 0) ? (thread_idx-1) : (process_count-1);
        int next_thread_idx = (thread_idx+1) % process_count;

        size_t bsize = 4 * std::max(n, m) * sizeof(size_t);
        std::unique_ptr<size_t[]> buf = std::make_unique<size_t[]>(bsize);
        size_t *buf_ptr = buf.get();
        int full_buf_size = sizeof(size_t) * bsize;
        MPI_Buffer_attach(buf_ptr, full_buf_size);

        double start, end;
        start = MPI_Wtime();
        #define DP(I, J) (dp[(I) + ((J) & dim_mask)*(m+1)])
        {
            for (size_t i = 0; i <= m; i++) {
                DP(i, 0) = 0;
            }
            for (size_t j = 1; j <= n; j++) {
                DP(0, j) = 0;
            }
            for (size_t it_idx = 0; it_idx < total_iterations; it_idx++) {
                if (it_idx >= thread_idx) {
                    size_t idx_offset = (it_idx - thread_idx);
                    size_t block_i = idx_offset % m_block_count;
                    size_t block_j = (idx_offset / m_block_count) * process_count + thread_idx;
                    if (block_j < n_block_count) {
                        size_t i_start = block_i * batch_size + 1;
                        size_t i_end = std::min((block_i + 1) * batch_size, m);
                        size_t j_start = block_j * batch_size + 1;
                        size_t j_end = std::min((block_j + 1) * batch_size, n);
                        DEBUG_PRINT("Thread #" << thread_idx+1 << " working on block (" << block_i << "; " << block_j << ")"
                            << ", i range [" << i_start << "; " << i_end << "]"
                            << ", j range [" << j_start << "; " << j_end << "]" << std::endl);
                        int block_size = i_end-i_start+1;
                        static_assert(sizeof(size_t) == sizeof(unsigned long));
                        if (j_start > 1) {
                            DEBUG_PRINT("Thread #" << thread_idx+1 << " receiving: i in [" << i_start << "; " << i_end << "], j = " << j_start-1 << " from thread #" << prev_thread_idx+1 << std::endl);
                            MPI_Recv(&DP(i_start, j_start-1), block_size, MPI_SIZE_T, prev_thread_idx, (int)MpiMessageTag::Row, MPI_COMM_WORLD, &status);
                        } else {
                            DEBUG_PRINT("Thread #" << thread_idx+1 << " skipping receive" << std::endl);
                        }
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
                                SET_DP(i, j, DP(i, j));
                            }
                        }
                        if (j_end < n) {
                            DEBUG_PRINT("Thread #" << thread_idx+1 << " sending: i in [" << i_start << "; " << i_end << "], j = " << j_end << " to thread #" << next_thread_idx+1 << std::endl);
                            MPI_Bsend(&DP(i_start, j_end), block_size, MPI_SIZE_T, (thread_idx + 1) % process_count, (int)MpiMessageTag::Row, MPI_COMM_WORLD);
                        }
                        if (i_end == m && j_end == n) {
                            DEBUG_PRINT("Thread #" << thread_idx+1 << " sending DP solution" << std::endl);
                            MPI_Send(&DP(m, n), 1, MPI_SIZE_T, 0, (int)MpiMessageTag::Solution, MPI_COMM_WORLD);
                        }
                    }
                }
            }
        }
        end = MPI_Wtime();
        MPI_Buffer_detach(&buf_ptr, &full_buf_size);
        #undef DP
    }

public:
    ParallelLcsSolver(ArenaMemoryAllocator &alloc, int process_count, size_t batch_size, int thread_idx) :
        LcsSolver(alloc), process_count(process_count), batch_size(batch_size), thread_idx(thread_idx) { }

    execution_result solve(const std::string &s1, const std::string &s2) override {
        double start, end;
        start = MPI_Wtime();
        solve_inner(s1, s2);
        size_t lcs_length = 0;
        MPI_Status status;
        if (thread_idx == 0) {
            MPI_Recv(&lcs_length, 1, MPI_SIZE_T, MPI_ANY_SOURCE, (int)MpiMessageTag::Solution, MPI_COMM_WORLD, &status);
        }
        end = MPI_Wtime();
#ifdef DEBUG_MODE
        sync_traceback();
#endif
        return execution_result(lcs_length, end-start);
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
        mpicerr << "Could not parse integer from '" << str << "'\n";
        exit(1);
    }
    return retval;
}

#ifdef DEBUG_MODE
int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);
    int mpi_rank, mpi_size;
    MPI_Comm_rank(MPI_COMM_WORLD, &mpi_rank);
    MPI_Comm_size(MPI_COMM_WORLD, &mpi_size);
    ArenaMemoryAllocator alloc(16*1024*1024);
    rotate(&argc, &argv, NULL);
    const size_t batch_size = safe_stoul(rotate(&argc, &argv, "Missing batch size parameter"));
    std::string s1 = std::string(rotate(&argc, &argv, "Could not read string 1"));
    std::string s2 = std::string(rotate(&argc, &argv, "Could not read string 2"));
    std::unique_ptr<LcsSolver> solver1 = std::make_unique<SerialLcsSolver>(alloc);
    std::unique_ptr<LcsSolver> solver2 = std::make_unique<ParallelLcsSolver>(alloc, mpi_size, batch_size, mpi_rank);
    auto sol1 = solver1->solve(s1, s2);
    auto sol2 = solver2->solve(s1, s2);
    mpicout << "Serial Traceback:\n";
    solver1->print_traceback_arr();
    mpicout << "Serial DP:\n";
    solver1->print_dp_arr();
    mpicout << "Parallel Traceback:\n";
    solver2->print_traceback_arr();
    mpicout << "Parallel DP:\n";
    solver2->print_dp_arr();
    if (mpi_rank == 0) {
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
    /*assert(sol1.length == sol2.length);*/
    MPI_Finalize();
}
#else // DEBUG_MODE

enum class SolverType {
    Serial,
    Parallel,
};

int main_wrapped(int argc, char **argv, int mpi_rank, int mpi_size) {
    rotate(&argc, &argv, NULL);
    const size_t SEED = 1234;
    const size_t UNIQUE_CHAR_COUNT = 8;
    const size_t RUN_COUNT = 5;

    SolverType solver_type;
    const std::string solver_type_str = std::string(rotate(&argc, &argv, "Missing solver type argument"));
    if (solver_type_str == "serial") { solver_type = SolverType::Serial; }
    else if (solver_type_str == "parallel") { solver_type = SolverType::Parallel; }
    else { mpicout << "Unknown type " << solver_type_str << ", expected serial or parallel" << std::endl; return 1; }

    const size_t string_length = safe_stoul(rotate(&argc, &argv, "Missing string length argument"));
    std::unique_ptr<ArenaMemoryAllocator> allocator;
    std::unique_ptr<LcsSolver> solver;
    std::string solver_info = "Unknown";
    if (solver_type == SolverType::Serial) {
        const size_t expected_memory_usage = 2 * sizeof(size_t) * (string_length + 1);
        allocator = std::make_unique<ArenaMemoryAllocator>(expected_memory_usage);
        solver = std::make_unique<SerialLcsSolver>(*allocator);
        solver_info = "Serial";
    } else if (solver_type == SolverType::Parallel) {
        const size_t batch_size = safe_stoul(rotate(&argc, &argv, "Missing batch size argument"));

        size_t block_count = (string_length / batch_size) + (string_length % batch_size == 0 ? 0 : 1);
        size_t max_allowed_threads = block_count;
        if (max_allowed_threads < mpi_size) {
            mpicout << "Too many threads, exiting" << std::endl;
            return 1;
        }

        const size_t expected_memory_usage = 4 * sizeof(size_t) * string_length * batch_size; // TODO: fix
        allocator = std::make_unique<ArenaMemoryAllocator>(expected_memory_usage);
        /*ParallelLcsSolver(ArenaMemoryAllocator &alloc, int process_count, size_t batch_size, int thread_idx) :*/
        solver = std::make_unique<ParallelLcsSolver>(*allocator, mpi_size, batch_size, mpi_rank);
        std::stringstream ss;
        ss << "Parallel Threads=" << mpi_size << " BatchSize=" << batch_size;
        solver_info = ss.str();
    } else { assert(false); }

    std::string s1, s2;
    if (mpi_rank == 0) {
        std::mt19937 rng(SEED);
        s1 = generate_string(rng, UNIQUE_CHAR_COUNT, string_length);
        s2 = generate_string(rng, UNIQUE_CHAR_COUNT, string_length);
    } else {
        s1.resize(string_length);
        s2.resize(string_length);
    }
    assert(MPI_Bcast(s1.data(), string_length, MPI_CHAR, 0, MPI_COMM_WORLD) == MPI_SUCCESS);
    assert(MPI_Bcast(s2.data(), string_length, MPI_CHAR, 0, MPI_COMM_WORLD) == MPI_SUCCESS);

    mpicout << solver_info << " Len=" << string_length << " Seed=" << SEED << " CharCount=" << UNIQUE_CHAR_COUNT << '\n';
    mpicout.flush();
    for (size_t i = 0; i < RUN_COUNT; i++) {
        auto result = solver->solve(s1, s2);
        mpicout <<
            "LCS: " << std::setw(7) << result.length <<
            " Time: " << std::fixed << std::setprecision(9) << result.time << '\n';
    }
    return 0;
}

int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);
    int mpi_rank, mpi_size;
    MPI_Comm_rank(MPI_COMM_WORLD, &mpi_rank);
    MPI_Comm_size(MPI_COMM_WORLD, &mpi_size);
    if (mpi_rank == 0) {
        mpicout = MpiSinglePrinter(std::cout);
        mpicerr = MpiSinglePrinter(std::cerr);
    }
    int retval = main_wrapped(argc, argv, mpi_rank, mpi_size);
    MPI_Finalize();
    return retval;
}
#endif // DEBUG_MODE
