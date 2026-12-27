#define FMT_HEADER_ONLY
#include <fmt/compile.h>
#include <fmt/format.h>
#include <mini/fmt.hpp>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string>

using namespace mini::literals;
using clock_type = std::chrono::steady_clock;

template <typename F>
double measure(const char* name, F&& f, int iterations) {
  for (int i = 0; i < 10000; ++i) (void)f(i & 1023);
  auto t0 = clock_type::now();
  std::size_t sink = 0;
  for (int i = 0; i < iterations; ++i) sink += f(i & 1023).size();
  auto t1 = clock_type::now();
  double ns = std::chrono::duration<double, std::nano>(t1 - t0).count() / iterations;
  std::cout << name << ": " << ns << " ns/iter (sink=" << sink << ")\n";
  return ns;
}

int main() {
  constexpr int N = 1000000;
  std::cout << "mini::fmt benchmark, integer {:>8} and double {:.4f}\n";
  measure("fmt runtime int", [](int i) { return fmt::format("{:>8}", i); }, N);
  measure("fmt compile int", [](int i) { return fmt::format(FMT_COMPILE("{:>8}"), i); }, N);
  measure("mini runtime int", [](int i) { return mini::format("{:>8}", i); }, N);
  measure("mini compiled int", [](int i) { return mini::format("{:>8}"_mcf, i); }, N);
  measure("fmt runtime double", [](int i) { return fmt::format("{:.4f}", i * 0.125); }, N);
  measure("fmt compile double", [](int i) { return fmt::format(FMT_COMPILE("{:.4f}"), i * 0.125); }, N);
  measure("mini runtime double", [](int i) { return mini::format("{:.4f}", i * 0.125); }, N);
  measure("mini compiled double", [](int i) { return mini::format("{:.4f}"_mcf, i * 0.125); }, N);
}
