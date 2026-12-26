#ifndef REQUEST_LOGGER_H
#define REQUEST_LOGGER_H

#include <crow_all.h>

#include <chrono>
#include <iostream>
#include <sstream>

/// Crow middleware that logs one line per request: method, path, status, latency.
struct RequestLogger {
    struct context {
        std::chrono::steady_clock::time_point start;
    };

    void before_handle(crow::request& /*req*/, crow::response& /*res*/, context& ctx) {
        ctx.start = std::chrono::steady_clock::now();
    }

    void after_handle(crow::request& req, crow::response& res, context& ctx) {
        auto elapsed = std::chrono::steady_clock::now() - ctx.start;
        auto micros = std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();
        // Build the line first so concurrent requests never interleave mid-line.
        std::ostringstream line;
        line << crow::method_name(req.method) << ' ' << req.url << ' ' << res.code << ' ' << (micros / 1000.0)
             << "ms\n";
        std::cout << line.str() << std::flush;
    }
};

#endif
