#include "LOB/OrderBook.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <streambuf>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

constexpr std::size_t kDefaultSamples = 100000;
constexpr std::size_t kMaximumSamples = 10000000;
constexpr std::size_t kBatchSize = 8192;

class NullBuffer final : public std::streambuf {
protected:
    int_type overflow(int_type character) override {
        return traits_type::not_eof(character);
    }

    std::streamsize xsputn(const char*, std::streamsize count) override {
        return count;
    }
};

std::size_t parseSampleCount(int argc, char** argv) {
    if (argc == 1) {
        return kDefaultSamples;
    }
    if (argc != 3 || std::string_view(argv[1]) != "--samples") {
        throw std::invalid_argument("usage: NanoLatencyBenchmark [--samples COUNT]");
    }

    std::size_t samples = 0;
    const std::string_view value(argv[2]);
    const auto result = std::from_chars(value.data(), value.data() + value.size(), samples);
    if (result.ec != std::errc{} || result.ptr != value.data() + value.size() ||
        samples == 0 || samples > kMaximumSamples) {
        throw std::invalid_argument("--samples must be between 1 and 10000000");
    }
    return samples;
}

template <typename Operation>
std::vector<double> measure(std::size_t samples, Operation operation) {
    std::vector<double> latencies;
    latencies.reserve(samples);

    while (latencies.size() < samples) {
        LOB::OrderBook book;
        const auto batchSize = std::min(kBatchSize, samples - latencies.size());
        operation(book, batchSize, latencies);
    }
    return latencies;
}

std::vector<double> measureAdds(std::size_t samples) {
    return measure(samples, [](LOB::OrderBook& book, std::size_t count,
                               std::vector<double>& latencies) {
        book.addOrder(1, 100, 1, LOB::Side::Buy);
        const auto firstId = latencies.size() + 2;
        for (std::size_t index = 0; index < count; ++index) {
            const auto start = std::chrono::steady_clock::now();
            book.addOrder(firstId + index, 100, 1, LOB::Side::Buy);
            const auto end = std::chrono::steady_clock::now();
            latencies.push_back(std::chrono::duration<double, std::nano>(end - start).count());
        }
    });
}

std::vector<double> measureCancels(std::size_t samples) {
    NullBuffer nullBuffer;
    auto* originalOutput = std::cout.rdbuf(&nullBuffer);
    try {
        auto latencies = measure(samples, [](LOB::OrderBook& book, std::size_t count,
                                             std::vector<double>& values) {
            const auto firstId = values.size() + 1;
            for (std::size_t index = 0; index < count; ++index) {
                book.addOrder(firstId + index, 100, 1, LOB::Side::Buy);
            }
            for (std::size_t index = 0; index < count; ++index) {
                const auto start = std::chrono::steady_clock::now();
                book.cancelOrder(firstId + index);
                const auto end = std::chrono::steady_clock::now();
                values.push_back(std::chrono::duration<double, std::nano>(end - start).count());
            }
        });
        std::cout.rdbuf(originalOutput);
        return latencies;
    } catch (...) {
        std::cout.rdbuf(originalOutput);
        throw;
    }
}

double percentile(const std::vector<double>& latencies, double quantile) {
    const auto rank = static_cast<std::size_t>(std::ceil(quantile * latencies.size()));
    return latencies[rank - 1];
}

void printResults(const char* operation, std::vector<double> latencies) {
    std::sort(latencies.begin(), latencies.end());
    const auto p50 = percentile(latencies, 0.50);
    const auto p99 = percentile(latencies, 0.99);
    const auto p999 = percentile(latencies, 0.999);
    std::cout << operation << ',' << latencies.size() << ',' << p50 << ',' << p99 << ',' << p999
              << '\n';
}

}  // namespace

int main(int argc, char** argv) {
    try {
        const auto samples = parseSampleCount(argc, argv);
        std::cout << std::fixed << std::setprecision(2);
        std::cout << "operation,samples,p50_ns,p99_ns,p99_9_ns\n";
        printResults("order_add", measureAdds(samples));
        printResults("order_cancel", measureCancels(samples));
    } catch (const std::exception& error) {
        std::cerr << "NanoLatencyBenchmark: " << error.what() << '\n';
        return 1;
    }
}
