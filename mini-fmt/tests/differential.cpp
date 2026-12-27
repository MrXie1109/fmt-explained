#define FMT_HEADER_ONLY
#include <fmt/format.h>
#include <fmt/ranges.h>
#include <mini/fmt.hpp>
#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

static int failures = 0, checks = 0;

template <typename... A>
void same(const char* label, const std::string& m, const std::string& f) {
  ++checks;
  if (m != f) {
    ++failures;
    std::cout << "MISMATCH " << label << "\n  mini: [" << m << "]\n  fmt : [" << f << "]\n";
  }
}
#define CHECK(fmt_literal, ...) \
  same(fmt_literal, mini::format(fmt_literal, __VA_ARGS__), fmt::format(fmt_literal, __VA_ARGS__))

int main() {
  // integers, signs, bases, padding
  CHECK("{}", 0); CHECK("{}", -1); CHECK("{}", 42); CHECK("{}", -2147483647 - 1);
  CHECK("{}", 18446744073709551615ULL); CHECK("{:+d}", 7); CHECK("{:+d}", -7);
  CHECK("{: d}", 7); CHECK("{: d}", -7); CHECK("{:05}", -42); CHECK("{:<05}", -42);
  CHECK("{:>6}", 42); CHECK("{:^7}", 42); CHECK("{:*^8}", "fmt");
  CHECK("{:#x}", 42); CHECK("{:#X}", 42); CHECK("{:#b}", 42); CHECK("{:#B}", 42);
  CHECK("{:#o}", 42); CHECK("{:#o}", 0); CHECK("{:#06x}", 254); CHECK("{:+08d}", 120);
  CHECK("{:<10}", 42); CHECK("{:>10}", "ab"); CHECK("{:^10}", "ab");
  CHECK("{:^10}", "中");
  // characters and booleans
  CHECK("{}", 'A'); CHECK("{:c}", 65); CHECK("{:d}", 'A'); CHECK("{:x}", 'A'); CHECK("{:?}", 'A');
  CHECK("{}", true); CHECK("{}", false); CHECK("{:d}", true); CHECK("{:s}", false);
  CHECK("{:>6}", true);
  // strings and width/precision
  CHECK("{}", "hello"); CHECK("{:10}", "hello"); CHECK("{:<10}", "hello"); CHECK("{:>10}", "hello");
  CHECK("{:^11}", "hi"); CHECK("{:.4}", "hello, world"); CHECK("{:6}", "中文"); CHECK("{:.3}", "中文");
  CHECK("{:.4}", "中文ab"); CHECK("{:.4}", "🐱🐱🐱"); CHECK("{:?}", "a\tb中");
  CHECK("{:?}", "a\nb\""); CHECK("{:10?}", "abc");
  // floats
  CHECK("{}", 0.0); CHECK("{}", -0.0); CHECK("{}", 1.0); CHECK("{}", 0.1); CHECK("{}", 1.23456789);
  CHECK("{}", 1e-4); CHECK("{}", 1e-5); CHECK("{}", 1e15); CHECK("{}", 1e16);
  CHECK("{}", 3.14159f); CHECK("{:.3f}", 3.14159); CHECK("{:.0f}", 0.1); CHECK("{:.2e}", 1234.5);
  CHECK("{:.3g}", 3.14159); CHECK("{:g}", 1234567.0);

  CHECK("{:+}", 1.0); CHECK("{: f}", 1.5); CHECK("{:08.2f}", -1.5);
  CHECK("{:.0e}", 9.5);
  CHECK("{:a}", 1.5); CHECK("{:a}", 1.0); CHECK("{:A}", 1.5); CHECK("{:.3a}", 1.5);
  CHECK("{}", std::numeric_limits<double>::infinity());
  CHECK("{}", -std::numeric_limits<double>::infinity());
  CHECK("{}", std::numeric_limits<double>::quiet_NaN());
  CHECK("{:F}", std::numeric_limits<double>::infinity());
  CHECK("{:10}", std::numeric_limits<double>::infinity());
  CHECK("{:.3}", 1.2345); CHECK("{:.3}", 123456.0); CHECK("{:g}", 1.0);
  // dynamic width/precision
  CHECK("{:{}}", 42, 6); CHECK("{:.{}f}", 3.14159, 2); CHECK("[{0:{1}.{2}f}]", 3.14159, 10, 2);
  CHECK("{:*^{}}", "x", 7);
  // escapes
  CHECK("{{}}", 1); CHECK("{{{0}}}", 42); CHECK("a{{b}}c", 1);
  // named args (mini copies by value; semantics should match)
  {
    auto m = mini::format("{name:>{width}}", mini::arg("name", "mini"), mini::arg("width", 8));
    auto f = fmt::format("{name:>{width}}", fmt::arg("name", "mini"), fmt::arg("width", 8));
    same("named dynamic", m, f);
  }
  {
    using namespace mini::literals;
    auto m = mini::format("{count:>4} {x:#x}", "count"_a = 7, "x"_a = 255);
    auto f = fmt::format("{count:>4} {x:#x}", fmt::arg("count", 7), fmt::arg("x", 255));
    same("static named", m, f);
  }
  // pointer-ish and bool format
  CHECK("{:x}", true); CHECK("{:c}", true ? 65 : 0);
  std::cout << "checks=" << checks << " failures=" << failures << "\n";
  return failures != 0;
}
