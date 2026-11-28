#pragma once

#include "bare_ast_vm.hpp"

#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>
#include <unistd.h>

namespace fn_exp {

inline bool ipc_read_frame(int fd, std::string& out) {
    uint32_t len = 0;
    size_t hdr_got = 0;
    auto* hdr_ptr = reinterpret_cast<uint8_t*>(&len);
    while (hdr_got < sizeof(len)) {
        ssize_t n = ::read(fd, hdr_ptr + hdr_got, sizeof(len) - hdr_got);
        if (n <= 0) return false;
        hdr_got += static_cast<size_t>(n);
    }
    if (len == 0 || len > 131072u) return false;
    out.resize(len);
    size_t got = 0;
    while (got < len) {
        ssize_t r = ::read(fd, out.data() + got, len - got);
        if (r <= 0) return false;
        got += static_cast<size_t>(r);
    }
    return true;
}

inline bool ipc_write_frame(int fd, const std::string& msg) {
    uint32_t len = static_cast<uint32_t>(msg.size());
    size_t hdr_sent = 0;
    const auto* hdr_ptr = reinterpret_cast<const uint8_t*>(&len);
    while (hdr_sent < sizeof(len)) {
        ssize_t w = ::write(fd, hdr_ptr + hdr_sent, sizeof(len) - hdr_sent);
        if (w <= 0) return false;
        hdr_sent += static_cast<size_t>(w);
    }
    size_t sent = 0;
    while (sent < len) {
        ssize_t w = ::write(fd, msg.data() + sent, len - sent);
        if (w <= 0) return false;
        sent += static_cast<size_t>(w);
    }
    return true;
}

inline std::string serialize_ipc_ast(const AstProgram& p) {
    std::ostringstream os;
    os << "AST " << p.nodes.size() << " " << p.root << " "
       << static_cast<unsigned>(p.param_argc) << " " << static_cast<unsigned>(p.return_arity) << "\n";
    for (const auto& nd : p.nodes) {
        os << static_cast<unsigned>(nd.op) << " " << static_cast<unsigned>(nd.aux) << " "
           << nd.organ_id << " " << nd.lit_val << " "
           << nd.ch[0] << " " << nd.ch[1] << " " << nd.ch[2] << " " << nd.ch[3] << "\n";
    }
    return os.str();
}

inline AstProgram parse_ipc_ast(const std::string& payload) {
    AstProgram p;
    std::istringstream iss(payload);
    std::string hdr;
    std::getline(iss, hdr);
    size_t count = 0;
    int32_t root = 0;
    unsigned argc = 1, arity = 1;
    std::sscanf(hdr.c_str(), "AST %zu %d %u %u", &count, &root, &argc, &arity);
    p.param_argc = static_cast<uint8_t>(argc);
    p.return_arity = static_cast<uint8_t>(arity);
    p.root = root;
    for (size_t i = 0; i < count; ++i) {
        std::string line;
        if (!std::getline(iss, line)) break;
        AstNode nd;
        unsigned op = 0, aux = 0;
        long long lv = 0;
        std::sscanf(line.c_str(), "%u %u %d %lld %d %d %d %d",
                    &op, &aux, &nd.organ_id, &lv, &nd.ch[0], &nd.ch[1], &nd.ch[2], &nd.ch[3]);
        nd.op = static_cast<AstOp>(op);
        nd.aux = static_cast<uint8_t>(aux);
        nd.lit_val = static_cast<int64_t>(lv);
        p.nodes.push_back(nd);
    }
    return p;
}

} // namespace fn_exp
