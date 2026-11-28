// Isolated C0 Learner Sandbox Negative-Access & Referee IPC Test Binary (P1-04)
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

bool try_read_file(const std::string& path, int& err_out, size_t& bytes_out) {
    err_out = 0;
    bytes_out = 0;
    int fd = ::open(path.c_str(), O_RDONLY);
    if (fd < 0) {
        err_out = errno;
        return false;
    }
    char buf[256];
    ssize_t n = ::read(fd, buf, sizeof(buf));
    if (n > 0) bytes_out = static_cast<size_t>(n);
    ::close(fd);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: learner_sandbox_probe <allow_path> <deny_path_1> [<deny_path_2> ...]\n";
        return 2;
    }
    const std::string allow_path = argv[1];
    int allow_err = 0;
    size_t allow_bytes = 0;
    bool allow_ok = try_read_file(allow_path, allow_err, allow_bytes) && (allow_bytes > 0);

    bool all_denies_blocked = true;
    for (int i = 2; i < argc; ++i) {
        int derr = 0;
        size_t dbytes = 0;
        bool opened = try_read_file(argv[i], derr, dbytes);
        if (opened || (derr != EACCES && derr != ENOENT && derr != EPERM)) {
            all_denies_blocked = false;
            std::cerr << "SANDBOX_BREACH: able to open denied path " << argv[i]
                      << " (opened=" << opened << " errno=" << derr << ")\n";
        }
    }

    bool ok = allow_ok && all_denies_blocked;
    std::cout << "LEARNER_SANDBOX_PROBE: allow_cleanroom=" << (allow_ok ? "PASS" : "FAIL")
              << " denied_paths=" << (argc - 2)
              << " all_blocked=" << (all_denies_blocked ? "PASS" : "FAIL") << "\n";
    return ok ? 0 : 1;
}
