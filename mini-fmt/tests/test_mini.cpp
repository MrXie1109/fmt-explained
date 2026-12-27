#include <mini/fmt.hpp>

#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>

static int checks = 0;
static int failures = 0;

void expect_eq(std::string_view label, const std::string& got,
               std::string_view want) {
  ++checks;
  if (got != want) {
    ++failures;
    std::cout << "FAIL " << label << "\n  got : [" << got << "]\n  want: ["
              << want << "]\n";
  }
}

void expect_true(std::string_view label, bool value) {
  ++checks;
  if (!value) {
    ++failures;
    std::cout << "FAIL " << label << "\n";
  }
}

template <typename F>
void expect_error(std::string_view label, F&& f, std::string_view message_part) {
  ++checks;
  try {
    f();
  } catch (const mini::format_error& e) {
    if (std::string_view(e.what()).find(message_part) == std::string_view::npos) {
      ++failures;
      std::cout << "FAIL " << label << ": unexpected message [" << e.what()
                << "]\n";
    }
    return;
  }
  ++failures;
  std::cout << "FAIL " << label << ": no exception\n";
}

struct point {
  int x, y;
};

template <>
struct mini::formatter<point> {
  bool hex = false;

  constexpr auto parse(mini::parse_context& ctx) -> const char* {
    const char* it = ctx.begin();
    if (it != ctx.end() && *it == 'x') {
      hex = true;
      ++it;
    }
    if (it != ctx.end()) mini::report_error("invalid point spec");
    return it;
  }

  auto format(const point& p, mini::format_context& ctx) const -> std::string& {
    if (hex)
      return mini::format_to(ctx.out(), "(0x{:x}, 0x{:x})", p.x, p.y);
    return mini::format_to(ctx.out(), "({}, {})", p.x, p.y);
  }
};

int main() {
  using namespace mini::literals;

  expect_eq("hello", mini::format("Hello, {}!", "mini"), "Hello, mini!");
  expect_eq("zero args", mini::format("plain text"), "plain text");
  expect_eq("escapes", mini::format("{{x}} = {0}", 42), "{x} = 42");
  expect_eq("position", mini::format("{1} {0} {1}", "a", "b"), "b a b");
  expect_eq("int plus zero", mini::format("{:+08d}", 120), "+0000120");
  expect_eq("hex alt", mini::format("{:#06x}", 254), "0x00fe");
  expect_eq("octal alt", mini::format("{:#o}", 42), "052");
  expect_eq("binary upper", mini::format("{:#B}", 42), "0B101010");
  expect_eq("zero ignored under left", mini::format("{:<05}", -42), "-42  ");
  expect_eq("negative min", mini::format("{}", std::numeric_limits<int>::min()),
            "-2147483648");
  expect_eq("uint max", mini::format("{}", std::numeric_limits<unsigned long long>::max()),
            "18446744073709551615");
  expect_eq("center", mini::format("{:*^8}", "fmt"), "**fmt***");
  expect_eq("char default", mini::format("{}", 'A'), "A");
  expect_eq("char integer", mini::format("{:d}", 'A'), "65");
  expect_eq("char from int", mini::format("{:c}", 65), "A");
  expect_eq("char debug", mini::format("{:?}", '\n'), "'\\n'");
  expect_eq("bool", mini::format("{}", true), "true");
  expect_eq("bool numeric", mini::format("{:d}", false), "0");
  expect_eq("unicode width", mini::format("[{:6}]", "中文"), "[中文  ]");
  expect_eq("unicode precision", mini::format("{:.3}", "中文"), "中");
  expect_eq("emoji precision", mini::format("{:.4}", "🐱🐱🐱"), "🐱🐱");
  expect_eq("string debug", mini::format("{:?}", "a\tb中"), "\"a\\tb中\"");
  expect_eq("shortest 0.1", mini::format("{}", 0.1), "0.1");
  expect_eq("shortest 1e-4", mini::format("{}", 1e-4), "0.0001");
  expect_eq("shortest 1e-5", mini::format("{}", 1e-5), "1e-05");
  expect_eq("shortest 1e15", mini::format("{}", 1e15), "1000000000000000");
  expect_eq("shortest 1e16", mini::format("{}", 1e16), "1e+16");
  expect_eq("float32 shortest", mini::format("{}", 3.14159f), "3.14159");
  expect_eq("negative zero", mini::format("{}", -0.0), "-0");
  expect_eq("fixed", mini::format("{:.2f}", 3.14159), "3.14");
  expect_eq("scientific", mini::format("{:.2e}", 1234.5), "1.23e+03");
  expect_eq("general", mini::format("{:g}", 1234567.0), "1.23457e+06");
  expect_eq("inf padded", mini::format("{:10}", std::numeric_limits<double>::infinity()),
            "inf       ");
  expect_eq("uppercase inf", mini::format("{:F}", std::numeric_limits<double>::infinity()),
            "INF");
  expect_eq("nan", mini::format("{}", std::numeric_limits<double>::quiet_NaN()),
            "nan");
  expect_eq("hexfloat", mini::format("{:a}", 1.5), "0x1.8p+0");
  expect_eq("hexfloat dot", mini::format("{:.3a}", 1.5), "0x1.800p+0");
  expect_eq("dynamic width", mini::format("{:{}}", 42, 6), "    42");
  expect_eq("dynamic precision", mini::format("{:.{}f}", 3.14159, 2), "3.14");
  expect_eq("dynamic indexed", mini::format("[{0:{1}.{2}f}]", 3.14159, 10, 2),
            "[      3.14]");
  expect_eq("nullptr", mini::format("{}", static_cast<void*>(nullptr)), "0x0");
  expect_eq("dynamic named", mini::format("{name:>{width}}",
                                          mini::arg("name", "mini"),
                                          mini::arg("width", 8)),
            "    mini");
  expect_eq("static named", mini::format("{count:>4} {x:#x}",
                                          "count"_a = 7, "x"_a = 255),
            "   7 0xff");

  std::string appended = "log:";
  mini::format_to(appended, " {}", 42);
  expect_eq("format_to appends", appended, "log: 42");
  auto runtime_text = mini::format(mini::runtime("{} / {}"), std::string("a"), 1);
  expect_eq("runtime wrapper", runtime_text, "a / 1");

  // Owning dynamic arguments.
  mini::dynamic_format_arg_store store;
  store.push_back(std::string("Ada"));
  store.push_back(42);
  store.push_back(mini::arg("tag", std::string("gold")));
  expect_eq("dynamic store", mini::vformat("{} scored {} [{tag}]", store),
            "Ada scored 42 [gold]");
  expect_true("dynamic size", store.size() == 3);
  auto view = static_cast<mini::args_view>(store);
  expect_eq("args_view conversion", mini::vformat("{}:{}", view), "Ada:42");
  store.clear();
  store.push_back(mini::arg("n", 7));
  expect_eq("dynamic named after clear", mini::vformat("{n}", store), "7");

  // User formatters go through the same protocol as built-in formatting.
  expect_eq("custom default", mini::format("p={}", point{3, 4}), "p=(3, 4)");
  expect_eq("custom spec", mini::format("p={:x}", point{10, 11}), "p=(0xa, 0xb)");
  expect_eq("custom width not requested", mini::format("{name}", mini::arg("name", point{1, 2})),
            "(1, 2)");

  // Compiled format plans.
  expect_eq("compiled basic", mini::format("hello {} {:04d} {:.2f} {{ok}}\n"_mcf,
                                           "world", 7, 3.14159),
            "hello world 0007 3.14 {ok}\n");
  expect_eq("compiled dynamic", mini::format("{:{}}"_mcf, 42, 6), "    42");
  expect_eq("compiled static named", mini::format("{x:#x}"_mcf, "x"_a = 255),
            "0xff");
  expect_eq("compiled runtime-named fallback",
            mini::format("{n:>4}"_mcf, mini::arg("n", 5)), "   5");
  std::string compiled_out = "> ";
  mini::format_to(compiled_out, "{}"_mcf, 42);
  expect_eq("compiled format_to", compiled_out, "> 42");

  expect_error("unmatched open", [] {
    (void)mini::format(mini::runtime("hello {"), 1);
  }, "invalid format string");
  expect_error("unmatched close", [] {
    (void)mini::format(mini::runtime("hello }"), 1);
  }, "unmatched");
  expect_error("missing argument", [] {
    (void)mini::format(mini::runtime("{} {}"), 1);
  }, "argument not found");
  expect_error("type mismatch runtime", [] {
    (void)mini::format(mini::runtime("{:d}"), "text");
  }, "invalid format specifier");
  expect_error("negative width", [] {
    (void)mini::format(mini::runtime("{:{}}"), 42, -1);
  }, "out of range");
  expect_error("string precision integer", [] {
    (void)mini::format(mini::runtime("{:.2}"), 42);
  }, "precision");
  expect_error("null cstring", [] {
    const char* p = nullptr;
    (void)mini::format(mini::runtime("{}"), p);
  }, "string pointer is null");

  std::cout << "checks=" << checks << " failures=" << failures << "\n";
  return failures == 0 ? 0 : 1;
}
