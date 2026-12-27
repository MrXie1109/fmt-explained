#ifndef MINI_FMT_HPP
#define MINI_FMT_HPP

// mini::fmt -- a small, readable formatting library for the book
// "{fmt} Explained", Part III.  C++20, header-only, no dependencies.
//
// It deliberately implements a subset of {fmt} 12.2.1.  The book explains
// every layer; the gaps are listed in code/mini-fmt/README.md.

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace mini {

class format_error : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

// Intentionally not constexpr: reaching this in a constant expression makes
// the expression non-constant and turns the format check into a compile error.
[[noreturn]] inline void report_error(const char* message) {
  throw format_error(message);
}

// ---------------------------------------------------------------------------
// fixed_string and named arguments
// ---------------------------------------------------------------------------

template <std::size_t N>
struct fixed_string {
  char data[N]{};

  constexpr fixed_string(const char (&s)[N]) {
    for (std::size_t i = 0; i < N; ++i) data[i] = s[i];
  }

  static constexpr std::size_t size = N - 1;
};

template <std::size_t N>
fixed_string(const char (&)[N]) -> fixed_string<N>;

template <fixed_string Name, typename T>
struct static_named_arg {
  using value_type = T;
  static constexpr std::string_view name =
      std::string_view(Name.data, Name.size);
  T value;
};

template <typename T>
struct runtime_named_arg {
  using value_type = T;
  std::string_view name;
  T value;
};

template <typename T>
struct is_named_arg : std::false_type {};

template <fixed_string Name, typename T>
struct is_named_arg<static_named_arg<Name, T>> : std::true_type {};

template <typename T>
struct is_named_arg<runtime_named_arg<T>> : std::true_type {};

template <typename T>
inline constexpr bool is_named_arg_v =
    is_named_arg<std::remove_cvref_t<T>>::value;

template <typename T>
struct is_static_named_arg : std::false_type {};

template <fixed_string Name, typename T>
struct is_static_named_arg<static_named_arg<Name, T>> : std::true_type {};

template <typename T>
struct unwrap_named {
  using type = T;
};

template <fixed_string Name, typename T>
struct unwrap_named<static_named_arg<Name, T>> {
  using type = T;
};

template <typename T>
struct unwrap_named<runtime_named_arg<T>> {
  using type = T;
};

template <typename T>
using unwrap_named_t = typename unwrap_named<std::remove_cvref_t<T>>::type;

template <typename Arg>
constexpr const auto& unwrap_arg(const Arg& arg) {
  if constexpr (is_named_arg_v<Arg>)
    return arg.value;
  else
    return arg;
}

template <typename Arg>
constexpr std::string_view arg_name(const Arg& arg) {
  if constexpr (is_named_arg_v<Arg>)
    return arg.name;
  else
    return {};
}

template <typename T>
auto arg(std::string_view name, T&& value)
    -> runtime_named_arg<std::decay_t<T>> {
  return {name, std::forward<T>(value)};
}

template <fixed_string Name>
struct arg_literal {
  template <typename T>
  auto operator=(T&& value) const
      -> static_named_arg<Name, std::decay_t<T>> {
    return {std::forward<T>(value)};
  }
};

namespace literals {

template <fixed_string Name>
constexpr auto operator""_a() -> arg_literal<Name> {
  return {};
}

}  // namespace literals

// ---------------------------------------------------------------------------
// Format specifications
// ---------------------------------------------------------------------------

enum class arg_kind {
  none,
  sint,
  uint,
  floating,
  boolean,
  character,
  cstring,
  string,
  pointer,
  custom,
  invalid
};

enum class align_kind { none, left, right, center };

struct format_specs {
  std::array<char, 4> fill{{' ', '\0', '\0', '\0'}};
  int fill_size = 1;
  align_kind align = align_kind::none;
  char sign = 0;          // 0, '+', '-', ' '
  bool alt = false;
  bool zero = false;
  int width = 0;
  int precision = -1;
  char type = 0;
  int width_index = -1;     // dynamic width argument, or -1
  int precision_index = -1; // dynamic precision argument, or -1
};

// ---------------------------------------------------------------------------
// Type mapping
// ---------------------------------------------------------------------------

template <typename T>
struct is_char_array : std::false_type {};

template <std::size_t N>
struct is_char_array<char[N]> : std::true_type {};

template <std::size_t N>
struct is_char_array<const char[N]> : std::true_type {};

template <typename T>
constexpr arg_kind kind_of() {
  using U = std::remove_cvref_t<T>;
  if constexpr (is_named_arg_v<U>) {
    return kind_of<unwrap_named_t<U>>();
  } else if constexpr (std::is_same_v<U, bool>) {
    return arg_kind::boolean;
  } else if constexpr (std::is_same_v<U, char>) {
    return arg_kind::character;
  } else if constexpr (std::is_integral_v<U>) {
    return std::is_signed_v<U> ? arg_kind::sint : arg_kind::uint;
  } else if constexpr (std::is_same_v<U, float> ||
                       std::is_same_v<U, double> ||
                       std::is_same_v<U, long double>) {
    return arg_kind::floating;
  } else if constexpr (is_char_array<U>::value) {
    return arg_kind::cstring;
  } else if constexpr (std::is_same_v<U, std::string> ||
                       std::is_same_v<U, std::string_view>) {
    return arg_kind::string;
  } else if constexpr (std::is_pointer_v<U>) {
    using P = std::remove_cv_t<std::remove_pointer_t<U>>;
    if constexpr (std::is_same_v<P, char>)
      return arg_kind::cstring;
    else if constexpr (std::is_void_v<P>)
      return arg_kind::pointer;
    else
      return arg_kind::invalid;
  } else if constexpr (std::is_null_pointer_v<U>) {
    return arg_kind::pointer;
  } else if constexpr (std::is_enum_v<U>) {
    return kind_of<std::underlying_type_t<U>>();
  } else {
    return arg_kind::custom;
  }
}

template <typename T>
inline constexpr arg_kind arg_kind_v = kind_of<T>();

template <typename T>
constexpr arg_kind arg_kind_of() {
  return kind_of<T>();
}

// ---------------------------------------------------------------------------
// Public protocol types for user formatters
// ---------------------------------------------------------------------------

struct format_context {
  std::string* out_;
  std::string& out() noexcept { return *out_; }
};

class parse_context {
 public:
  using iterator = const char*;

  constexpr explicit parse_context(std::string_view spec = {})
      : begin_(spec.data()), end_(spec.data() + spec.size()) {}

  constexpr auto begin() const noexcept -> iterator { return begin_; }
  constexpr auto end() const noexcept -> iterator { return end_; }
  constexpr void advance_to(iterator it) noexcept { begin_ = it; }

 private:
  const char* begin_;
  const char* end_;
};

template <typename T, typename Char = char>
struct formatter {
  formatter() = delete;
};

// ---------------------------------------------------------------------------
// Type-erased argument view
// ---------------------------------------------------------------------------

struct arg_view;

using custom_format_fn = void (*)(const void*, std::string_view,
                                  format_context&);

struct custom_handle {
  const void* value = nullptr;
  custom_format_fn format = nullptr;
};

struct arg_view {
  arg_kind kind = arg_kind::none;
  unsigned char float_rank = 0;  // 1=float, 2=double, 3=long double
  union storage {
    long long sint;
    unsigned long long uint;
    long double floating;
    bool boolean;
    char character;
    const char* cstring;
    std::string_view string;
    const void* pointer;
    custom_handle custom;
    storage() {}
  } value{};

  template <typename T>
  static arg_view from(const T& x);
};

template <typename T>
struct formatter_check {
  static constexpr bool value =
      std::is_default_constructible_v<formatter<std::remove_cvref_t<T>>>;
};

template <typename T>
void format_custom_impl(const void* value, std::string_view spec,
                        format_context& ctx) {
  using U = std::remove_cvref_t<T>;
  formatter<U> f;
  parse_context pc(spec);
  auto it = f.parse(pc);
  if (it != pc.end()) report_error("invalid format specifier");
  (void)f.format(*static_cast<const U*>(value), ctx);
}

template <typename T>
auto arg_view::from(const T& x) -> arg_view {
  using U = std::remove_cvref_t<T>;
  if constexpr (is_named_arg_v<U>) {
    return from(unwrap_arg(x));
  } else if constexpr (std::is_same_v<U, bool>) {
    arg_view a;
    a.kind = arg_kind::boolean;
    a.value.boolean = x;
    return a;
  } else if constexpr (std::is_same_v<U, char>) {
    arg_view a;
    a.kind = arg_kind::character;
    a.value.character = x;
    return a;
  } else if constexpr (std::is_integral_v<U>) {
    arg_view a;
    if constexpr (std::is_signed_v<U>) {
      a.kind = arg_kind::sint;
      a.value.sint = static_cast<long long>(x);
    } else {
      a.kind = arg_kind::uint;
      a.value.uint = static_cast<unsigned long long>(x);
    }
    return a;
  } else if constexpr (std::is_same_v<U, float> ||
                       std::is_same_v<U, double> ||
                       std::is_same_v<U, long double>) {
    arg_view a;
    a.kind = arg_kind::floating;
    a.value.floating = static_cast<long double>(x);
    if constexpr (std::is_same_v<U, float>) a.float_rank = 1;
    else if constexpr (std::is_same_v<U, double>) a.float_rank = 2;
    else a.float_rank = 3;
    return a;
  } else if constexpr (is_char_array<U>::value) {
    arg_view a;
    a.kind = arg_kind::cstring;
    a.value.cstring = x;
    return a;
  } else if constexpr (std::is_same_v<U, std::string>) {
    arg_view a;
    a.kind = arg_kind::string;
    a.value.string = std::string_view(x);
    return a;
  } else if constexpr (std::is_same_v<U, std::string_view>) {
    arg_view a;
    a.kind = arg_kind::string;
    a.value.string = x;
    return a;
  } else if constexpr (std::is_pointer_v<U>) {
    using P = std::remove_cv_t<std::remove_pointer_t<U>>;
    if constexpr (std::is_same_v<P, char>) {
      arg_view a;
      a.kind = arg_kind::cstring;
      a.value.cstring = x;
      return a;
    } else if constexpr (std::is_void_v<P>) {
      arg_view a;
      a.kind = arg_kind::pointer;
      a.value.pointer = x;
      return a;
    } else {
      static_assert(std::is_void_v<P>,
                    "mini::fmt formats only void pointers directly");
      return {};
    }
  } else if constexpr (std::is_null_pointer_v<U>) {
    arg_view a;
    a.kind = arg_kind::pointer;
    a.value.pointer = nullptr;
    return a;
  } else if constexpr (std::is_enum_v<U>) {
    return from(static_cast<std::underlying_type_t<U>>(x));
  } else {
    static_assert(formatter_check<U>::value,
                  "mini::formatter<T> is not specialized for this type");
    arg_view a;
    a.kind = arg_kind::custom;
    a.value.custom.value = &x;
    a.value.custom.format = &format_custom_impl<U>;
    return a;
  }
}

struct name_entry {
  std::string_view name;
  int id = -1;
};

struct args_view {
  const arg_view* values = nullptr;
  std::size_t count = 0;
  const name_entry* names = nullptr;
  std::size_t name_count = 0;

  const arg_view& get(int id) const {
    if (id < 0 || static_cast<std::size_t>(id) >= count)
      report_error("argument not found");
    return values[id];
  }

  int get_id(std::string_view name) const {
    for (std::size_t i = 0; i < name_count; ++i) {
      if (!names[i].name.empty() && names[i].name == name) return names[i].id;
    }
    return -1;
  }
};

template <typename... Args>
class arg_store {
  static constexpr std::size_t N = sizeof...(Args);
  static constexpr std::size_t ArrayN = N == 0 ? 1 : N;

  std::array<arg_view, ArrayN> values_{};
  std::array<name_entry, ArrayN> names_{};
  std::size_t count_ = 0;

  template <std::size_t... I>
  void init_names(std::index_sequence<I...>, const Args&... args) {
    ((names_[I] = {arg_name(args), static_cast<int>(I)}), ...);
  }

  template <typename Arg>
  void push_arg(const Arg& a) {
    const std::size_t id = count_++;
    values_[id] = arg_view::from(unwrap_arg(a));
  }

 public:
  explicit arg_store(const Args&... args) {
    init_names(std::index_sequence_for<Args...>{}, args...);
    (push_arg(args), ...);
  }

  args_view view() const {
    return {values_.data(), count_, names_.data(), N};
  }
};

template <typename... Args>
auto make_args(Args&... args) -> arg_store<Args...> {
  return arg_store<Args...>(args...);
}

// ---------------------------------------------------------------------------
// Owning, dynamic argument storage
// ---------------------------------------------------------------------------

class dynamic_format_arg_store {
  struct node_base {
    virtual ~node_base() = default;
  };

  template <typename T>
  struct node final : node_base {
    template <typename U>
    explicit node(U&& u) : value(std::forward<U>(u)) {}
    T value;
  };

  std::vector<std::unique_ptr<node_base>> nodes_;
  std::vector<arg_view> values_;
  std::vector<name_entry> names_;
  std::vector<std::unique_ptr<std::string>> owned_names_;

  template <typename T>
  static constexpr bool is_owned_string_v =
      is_char_array<std::remove_cvref_t<T>>::value ||
      std::is_same_v<std::decay_t<T>, std::string> ||
      std::is_same_v<std::decay_t<T>, std::string_view> ||
      std::is_same_v<std::decay_t<T>, const char*> ||
      std::is_same_v<std::decay_t<T>, char*>;

  std::string_view own_name(std::string_view name) {
    owned_names_.push_back(std::make_unique<std::string>(name));
    return *owned_names_.back();
  }

  template <typename V>
  void push_entry(V&& value, std::string_view name) {
    const int id = static_cast<int>(values_.size());
    if constexpr (is_owned_string_v<V>) {
      auto p = std::make_unique<node<std::string>>(std::string(std::forward<V>(value)));
      node_base* raw = p.get();
      nodes_.push_back(std::move(p));
      values_.push_back(arg_view::from(static_cast<node<std::string>*>(raw)->value));
    } else {
      using U = std::decay_t<V>;
      auto p = std::make_unique<node<U>>(std::forward<V>(value));
      node_base* raw = p.get();
      nodes_.push_back(std::move(p));
      values_.push_back(arg_view::from(static_cast<node<U>*>(raw)->value));
    }
    names_.push_back({name, id});
  }

 public:
  dynamic_format_arg_store() = default;

  template <typename T>
  void push_back(T&& value) {
    using U = std::decay_t<T>;
    if constexpr (is_named_arg_v<U>) {
      std::string_view name = arg_name(value);
      if constexpr (!is_static_named_arg<U>::value) name = own_name(name);
      auto&& inner = std::forward<T>(value).value;
      push_entry(std::forward<decltype(inner)>(inner), name);
    } else {
      push_entry(std::forward<T>(value), {});
    }
  }

  void clear() {
    nodes_.clear();
    values_.clear();
    names_.clear();
    owned_names_.clear();
  }

  auto size() const noexcept -> std::size_t { return values_.size(); }

  operator args_view() const {
    return {values_.data(), values_.size(), names_.data(), names_.size()};
  }
};

// ---------------------------------------------------------------------------
// Format-spec parser shared by runtime formatting and compile-time checking
// ---------------------------------------------------------------------------

inline constexpr bool is_digit(char c) { return c >= '0' && c <= '9'; }

inline constexpr bool is_ident_start(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

inline constexpr bool is_ident_char(char c) {
  return is_ident_start(c) || is_digit(c);
}

inline constexpr int utf8_length(unsigned char c) {
  if (c < 0x80) return 1;
  if ((c >> 5) == 0x6) return 2;
  if ((c >> 4) == 0xE) return 3;
  if ((c >> 3) == 0x1E) return 4;
  return 1;
}

inline constexpr bool is_numeric_kind(arg_kind k) {
  return k == arg_kind::sint || k == arg_kind::uint ||
         k == arg_kind::floating || k == arg_kind::boolean ||
         k == arg_kind::character;
}

inline constexpr bool is_integer_kind(arg_kind k) {
  return k == arg_kind::sint || k == arg_kind::uint ||
         k == arg_kind::boolean || k == arg_kind::character;
}

template <typename Provider>
constexpr auto parse_nonnegative_int(std::string_view fmt, std::size_t& pos,
                           Provider& p) -> int {
  unsigned long long value = 0;
  const std::size_t start = pos;
  while (pos < fmt.size() && is_digit(fmt[pos])) {
    value = value * 10 + static_cast<unsigned>(fmt[pos] - '0');
    if (value > static_cast<unsigned long long>(
                    std::numeric_limits<int>::max())) {
      p.fail("number is too big");
    }
    ++pos;
  }
  if (pos == start) p.fail("invalid format string");
  return static_cast<int>(value);
}

template <typename Provider>
constexpr auto parse_arg_id(std::string_view fmt, std::size_t& pos,
                            Provider& p) -> int {
  if (pos >= fmt.size()) p.fail("invalid format string");
  const char c = fmt[pos];
  if (c == '}' || c == ':') return p.next_auto_id();

  if (is_digit(c)) {
    if (c == '0') {
      ++pos;
      if (pos >= fmt.size() || (fmt[pos] != '}' && fmt[pos] != ':'))
        p.fail("invalid format string");
      return p.check_index(0);
    }
    const int id = parse_nonnegative_int(fmt, pos, p);
    if (pos >= fmt.size() || (fmt[pos] != '}' && fmt[pos] != ':'))
      p.fail("invalid format string");
    return p.check_index(id);
  }

  if (!is_ident_start(c)) p.fail("invalid format string");
  const std::size_t start = pos++;
  while (pos < fmt.size() && is_ident_char(fmt[pos])) ++pos;
  if (pos >= fmt.size() || (fmt[pos] != '}' && fmt[pos] != ':'))
    p.fail("invalid format string");
  return p.check_name(fmt.substr(start, pos - start));
}

template <typename Provider>
constexpr void parse_dynamic_spec(std::string_view fmt, std::size_t& pos, int& out_value,
                        int& out_index, Provider& p) {
  if (pos < fmt.size() && is_digit(fmt[pos])) {
    out_value = parse_nonnegative_int(fmt, pos, p);
    out_index = -1;
    return;
  }
  if (pos >= fmt.size() || fmt[pos] != '{')
    p.fail("invalid format string");
  ++pos;
  // A nested field may only contain an argument id.  parse_arg_id also
  // accepts ':' as a top-level terminator, so we check for '}' ourselves.
  const int index = parse_arg_id(fmt, pos, p);
  if (pos >= fmt.size() || fmt[pos] != '}') p.fail("invalid format string");
  ++pos;
  const arg_kind k = p.kind_at(index);
  if (k != arg_kind::sint && k != arg_kind::uint)
    p.fail("width/precision is not integer");
  out_value = 0;
  out_index = index;
}

inline constexpr bool type_allowed(arg_kind k, char type) {
  switch (type) {
    case 0:
      return true;
    case 'd':
    case 'x':
    case 'X':
    case 'o':
    case 'b':
    case 'B':
      return is_integer_kind(k);
    case 'c':
      return is_integer_kind(k) && k != arg_kind::boolean;
    case 's':
      return k == arg_kind::boolean || k == arg_kind::string ||
             k == arg_kind::cstring;
    case '?':
      return k == arg_kind::character || k == arg_kind::string ||
             k == arg_kind::cstring;
    case 'e':
    case 'E':
    case 'f':
    case 'F':
    case 'g':
    case 'G':
    case 'a':
    case 'A':
      return k == arg_kind::floating;
    case 'p':
      return k == arg_kind::pointer || k == arg_kind::cstring;
    default:
      return false;
  }
}

template <typename Provider>
constexpr void parse_specs(std::string_view fmt, std::size_t& pos, format_specs& specs,
                 arg_kind kind, Provider& p) {
  // [fill]align
  if (pos + 1 < fmt.size()) {
    const unsigned char first = static_cast<unsigned char>(fmt[pos]);
    const int n = utf8_length(first);
    if (pos + static_cast<std::size_t>(n) < fmt.size()) {
      const char next = fmt[pos + static_cast<std::size_t>(n)];
      if (next == '<' || next == '>' || next == '^') {
        if (fmt[pos] == '{' || fmt[pos] == '}') p.fail("invalid fill");
        specs.fill_size = n;
        for (int i = 0; i < n; ++i) specs.fill[i] = fmt[pos + i];
        specs.align = next == '<'   ? align_kind::left
                      : next == '>' ? align_kind::right
                                    : align_kind::center;
        pos += n + 1;
      }
    }
  }
  if (specs.align == align_kind::none && pos < fmt.size() &&
      (fmt[pos] == '<' || fmt[pos] == '>' || fmt[pos] == '^')) {
    specs.align = fmt[pos] == '<'   ? align_kind::left
                  : fmt[pos] == '>' ? align_kind::right
                                    : align_kind::center;
    ++pos;
  }

  // sign
  if (pos < fmt.size() &&
      (fmt[pos] == '+' || fmt[pos] == '-' || fmt[pos] == ' ')) {
    if (kind != arg_kind::sint && kind != arg_kind::floating)
      p.fail("invalid sign for this argument");
    specs.sign = fmt[pos++];
  }

  // '#'
  if (pos < fmt.size() && fmt[pos] == '#') {
    if (!is_numeric_kind(kind)) p.fail("'#' requires a numeric argument");
    if (kind == arg_kind::floating)
      p.fail("alternate form for floating point is not supported");
    specs.alt = true;
    ++pos;
  }

  // '0'
  if (pos < fmt.size() && fmt[pos] == '0') {
    if (!is_numeric_kind(kind))
      p.fail("format specifier requires numeric argument");
    if (specs.align == align_kind::none) {
      specs.align = align_kind::right;
      specs.zero = true;
    }
    ++pos;
  }

  // width
  if (pos < fmt.size() && (is_digit(fmt[pos]) || fmt[pos] == '{')) {
    parse_dynamic_spec(fmt, pos, specs.width, specs.width_index, p);
  }

  // precision
  if (pos < fmt.size() && fmt[pos] == '.') {
    if (!(kind == arg_kind::floating || kind == arg_kind::string ||
          kind == arg_kind::cstring))
      p.fail("precision is not allowed for this argument");
    ++pos;
    parse_dynamic_spec(fmt, pos, specs.precision, specs.precision_index, p);
    if (specs.precision_index < 0 && specs.precision < 0)
      p.fail("invalid precision");
  }

  // locale is outside the mini subset
  if (pos < fmt.size() && fmt[pos] == 'L') p.fail("locale is not supported");

  // presentation type
  if (pos < fmt.size() && fmt[pos] != '}') {
    const char t = fmt[pos];
    if (!type_allowed(kind, t)) p.fail("invalid format specifier");
    if (t == 'c' && kind == arg_kind::boolean)
      p.fail("invalid format specifier for bool");
    specs.type = t;
    ++pos;
  }
  if (pos < fmt.size() && fmt[pos] != '}') p.fail("invalid format specifier");
}

// ---------------------------------------------------------------------------
// Compile-time validation
// ---------------------------------------------------------------------------

template <typename T>
constexpr auto parse_custom_for(parse_context& pc) -> const char* {
  using U = unwrap_named_t<T>;
  if constexpr (arg_kind_of<U>() == arg_kind::custom) {
    static_assert(formatter_check<U>::value,
                  "mini::formatter<T> is not specialized for this type");
    formatter<U> f;
    return f.parse(pc);
  } else {
    return pc.begin();
  }
}

inline constexpr std::size_t find_field_end(std::string_view fmt,
                                            std::size_t spec_start) {
  int depth = 0;
  for (std::size_t i = spec_start; i < fmt.size(); ++i) {
    if (fmt[i] == '{') ++depth;
    else if (fmt[i] == '}') {
      if (depth == 0) return i;
      --depth;
    }
  }
  return fmt.size();
}

template <typename... Args>
class compile_checker {
  static constexpr std::size_t N = sizeof...(Args);
  static constexpr std::size_t ArrayN = N == 0 ? 1 : N;

  std::array<arg_kind, ArrayN> kinds_{};
  std::array<name_entry, ArrayN> names_{};
  std::array<const char* (*)(parse_context&), ArrayN> parsers_{};
  int next_auto_ = 0;
  bool manual_ = false;

  template <std::size_t... I>
  constexpr void init(std::index_sequence<I...>) {
    ((kinds_[I] = arg_kind_of<Args>()), ...);
    ((parsers_[I] = &parse_custom_for<Args>), ...);
    // names are set by init_names because they need the argument list.
  }

  template <typename Arg, std::size_t I>
  static constexpr name_entry make_name() {
    if constexpr (is_named_arg_v<Arg>) {
      using U = std::remove_cvref_t<Arg>;
      if constexpr (is_static_named_arg<U>::value) {
        return {U::name, static_cast<int>(I)};
      }
    }
    return {{}, static_cast<int>(I)};
  }

  template <std::size_t... I>
  constexpr void init_names(std::index_sequence<I...>) {
    ((names_[I] = make_name<Args, I>()), ...);
  }

 public:
  constexpr compile_checker() {
    init(std::index_sequence_for<Args...>{});
    init_names(std::index_sequence_for<Args...>{});
  }

  [[noreturn]] constexpr void fail(const char* message) {
    report_error(message);
  }

  constexpr int next_auto_id() {
    if (manual_) fail("cannot switch from manual to automatic argument indexing");
    if (next_auto_ >= static_cast<int>(N)) fail("argument not found");
    return next_auto_++;
  }

  constexpr int check_index(int id) {
    if (!manual_ && next_auto_ > 0)
      fail("cannot switch from automatic to manual argument indexing");
    manual_ = true;
    if (id < 0 || id >= static_cast<int>(N)) fail("argument not found");
    return id;
  }

  constexpr int check_name(std::string_view name) {
    manual_ = true;
    for (std::size_t i = 0; i < N; ++i) {
      if (!names_[i].name.empty() && names_[i].name == name)
        return names_[i].id;
    }
    fail("argument not found");
  }

  constexpr arg_kind kind_at(int id) const {
    if (id < 0 || id >= static_cast<int>(N)) return arg_kind::none;
    return kinds_[id];
  }

  constexpr void validate_custom(int id, std::string_view spec) {
    if (id < 0 || id >= static_cast<int>(N)) fail("argument not found");
    parse_context pc(spec);
    const char* end = parsers_[id](pc);
    if (end != pc.end()) fail("invalid format specifier");
  }
};

template <typename... Args>
constexpr void validate_format_core(std::string_view fmt,
                                    compile_checker<Args...>& p) {
  std::size_t pos = 0;
  while (pos < fmt.size()) {
    const char c = fmt[pos++];
    if (c == '{') {
      if (pos < fmt.size() && fmt[pos] == '{') {
        ++pos;
        continue;
      }
      const int id = parse_arg_id(fmt, pos, p);
      if (pos < fmt.size() && fmt[pos] == ':') {
        ++pos;
        if (p.kind_at(id) == arg_kind::custom) {
          const std::size_t spec_start = pos;
          const std::size_t end = find_field_end(fmt, spec_start);
          if (end >= fmt.size()) p.fail("unmatched '{' in format string");
          p.validate_custom(id, fmt.substr(spec_start, end - spec_start));
          pos = end;
        } else {
          format_specs specs;
          parse_specs(fmt, pos, specs, p.kind_at(id), p);
        }
      } else if (p.kind_at(id) == arg_kind::custom) {
        p.validate_custom(id, {});
      }
      if (pos >= fmt.size() || fmt[pos] != '}') p.fail("invalid format string");
      ++pos;
    } else if (c == '}') {
      if (pos >= fmt.size() || fmt[pos] != '}')
        p.fail("unmatched '}' in format string");
      ++pos;
    }
  }
}

template <typename... Args>
inline constexpr bool has_runtime_named_args =
    ((is_named_arg_v<Args> &&
      !is_static_named_arg<std::remove_cvref_t<Args>>::value) ||
     ...);

template <typename... Args>
consteval void validate_format_string(std::string_view fmt) {
  // Dynamic names are a documented limitation of mini: compile-time checking
  // is skipped for the whole format string when any fmt::arg (rather than
  // "name"_a) is present.  Runtime checks still apply.
  if constexpr (has_runtime_named_args<Args...>) {
    return;
  } else {
    compile_checker<Args...> checker;
    validate_format_core<Args...>(fmt, checker);
  }
}

struct runtime_format_string {
  std::string_view str;
};

inline auto runtime(std::string_view s) -> runtime_format_string {
  return {s};
}

template <typename... Args>
struct basic_format_string {
  std::string_view str;

  template <std::size_t N>
  consteval basic_format_string(const char (&s)[N]) : str(s, N - 1) {
    validate_format_string<Args...>(str);
  }

  basic_format_string(runtime_format_string r) : str(r.str) {}
};

template <typename... Args>
struct format_string_builder {
  using type = basic_format_string<Args...>;
};

// The nested type makes format_string<Args...> a non-deduced context.  Only
// the argument pack of format() determines Args...; the literal is then
// checked by the consteval constructor of basic_format_string<Args...>.
template <typename... Args>
using format_string = typename format_string_builder<Args...>::type;

// ---------------------------------------------------------------------------
// Runtime parsing and formatting
// ---------------------------------------------------------------------------

struct runtime_provider {
  const args_view& args;
  int next_auto = 0;
  bool manual = false;

  [[noreturn]] void fail(const char* message) { report_error(message); }

  int next_auto_id() {
    if (manual) fail("cannot switch from manual to automatic argument indexing");
    if (next_auto >= static_cast<int>(args.count)) fail("argument not found");
    return next_auto++;
  }

  int check_index(int id) {
    if (!manual && next_auto > 0)
      fail("cannot switch from automatic to manual argument indexing");
    manual = true;
    if (id < 0 || id >= static_cast<int>(args.count)) fail("argument not found");
    return id;
  }

  int check_name(std::string_view name) {
    manual = true;
    const int id = args.get_id(name);
    if (id < 0) fail("argument not found");
    return id;
  }

  arg_kind kind_at(int id) const { return args.get(id).kind; }
};

inline void append_display_width_limited(std::string& out,
                                         std::string_view text,
                                         int limit, int& width_used) {
  std::size_t pos = 0;
  while (pos < text.size()) {
    const unsigned char c = static_cast<unsigned char>(text[pos]);
    const int n = utf8_length(c);
    const std::size_t take = pos + static_cast<std::size_t>(n) <= text.size()
                                 ? static_cast<std::size_t>(n)
                                 : 1;
    const unsigned char lead = c;
    const int w = (lead >= 0x80) ? 2 : 1;  // estimate: non-ASCII = 2 columns
    if (width_used + w > limit) break;
    out.append(text.substr(pos, take));
    width_used += w;
    pos += take;
  }
}

inline int display_width_of(std::string_view text) {
  int w = 0;
  for (std::size_t pos = 0; pos < text.size();) {
    const int n = utf8_length(static_cast<unsigned char>(text[pos]));
    const std::size_t take =
        pos + static_cast<std::size_t>(n) <= text.size()
            ? static_cast<std::size_t>(n)
            : 1;
    w += static_cast<unsigned char>(text[pos]) >= 0x80 ? 2 : 1;
    pos += take;
  }
  return w;
}

inline void append_fill(std::string& out, const format_specs& specs, int n) {
  for (int i = 0; i < n; ++i)
    out.append(specs.fill.data(), static_cast<std::size_t>(specs.fill_size));
}

inline void append_padded_text(std::string& out, std::string_view content,
                               int display_width, const format_specs& specs,
                               bool numeric_default) {
  const bool right_default = numeric_default;
  align_kind a = specs.align;
  if (a == align_kind::none)
    a = right_default ? align_kind::right : align_kind::left;
  const int padding = specs.width > display_width
                          ? specs.width - display_width
                          : 0;
  int left = 0;
  if (a == align_kind::right) left = padding;
  else if (a == align_kind::center) left = padding / 2;
  const int right = padding - left;
  append_fill(out, specs, left);
  out.append(content);
  append_fill(out, specs, right);
}

inline const char* base_prefix(const format_specs& specs, char type,
                               int& prefix_len) {
  if (!specs.alt) return "";
  if (type == 'x') return (prefix_len = 2, "0x");
  if (type == 'X') return (prefix_len = 2, "0X");
  if (type == 'b') return (prefix_len = 2, "0b");
  if (type == 'B') return (prefix_len = 2, "0B");
  if (type == 'o') return (prefix_len = 1, "0");
  return "";
}

inline char hex_digit(unsigned v, bool upper) {
  return static_cast<char>(v < 10 ? '0' + v : (upper ? 'A' : 'a') + (v - 10));
}

inline void format_unsigned_digits(std::string& out, unsigned long long value,
                                   unsigned base, bool upper) {
  char buf[66];
  int n = 0;
  if (value == 0) buf[n++] = '0';
  while (value != 0) {
    buf[n++] = hex_digit(static_cast<unsigned>(value % base), upper);
    value /= base;
  }
  while (n > 0) out.push_back(buf[--n]);
}

inline void format_integer(std::string& out, const arg_view& v,
                           const format_specs& specs) {
  const char type = specs.type ? specs.type : 'd';
  if (type == 'c') {
    const unsigned long long code =
        v.kind == arg_kind::sint
            ? static_cast<unsigned long long>(v.value.sint)
            : v.kind == arg_kind::uint ? v.value.uint
                                       : static_cast<unsigned char>(v.value.character);
    std::string s;
    if (code <= 0x10FFFF) {
      if (code < 0x80) s.push_back(static_cast<char>(code));
      else if (code < 0x800) {
        s.push_back(static_cast<char>(0xC0 | (code >> 6)));
        s.push_back(static_cast<char>(0x80 | (code & 0x3F)));
      } else if (code < 0x10000) {
        s.push_back(static_cast<char>(0xE0 | (code >> 12)));
        s.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        s.push_back(static_cast<char>(0x80 | (code & 0x3F)));
      } else {
        s.push_back(static_cast<char>(0xF0 | (code >> 18)));
        s.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
        s.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
        s.push_back(static_cast<char>(0x80 | (code & 0x3F)));
      }
    }
    append_padded_text(out, s, display_width_of(s), specs, false);
    return;
  }

  bool negative = false;
  unsigned long long magnitude = 0;
  if (v.kind == arg_kind::sint) {
    negative = v.value.sint < 0;
    magnitude = negative
                    ? 0ULL - static_cast<unsigned long long>(v.value.sint)
                    : static_cast<unsigned long long>(v.value.sint);
  } else if (v.kind == arg_kind::uint) {
    magnitude = v.value.uint;
  } else if (v.kind == arg_kind::boolean) {
    magnitude = v.value.boolean ? 1 : 0;
  } else if (v.kind == arg_kind::character) {
    magnitude = static_cast<unsigned char>(v.value.character);
  }

  unsigned base = 10;
  bool upper = false;
  if (type == 'x' || type == 'X') {
    base = 16;
    upper = type == 'X';
  } else if (type == 'o') base = 8;
  else if (type == 'b' || type == 'B') {
    base = 2;
    upper = type == 'B';
  }

  std::string sign;
  if (negative) sign = "-";
  else if (specs.sign == '+') sign = "+";
  else if (specs.sign == ' ') sign = " ";

  std::string digits;
  format_unsigned_digits(digits, magnitude, base, upper);

  int plen = 0;
  const char* prefix = base_prefix(specs, type, plen);
  if (type == 'o' && magnitude == 0) {
    prefix = "";
    plen = 0;
  }
  std::string head = sign + std::string(prefix, static_cast<std::size_t>(plen));
  const int width = static_cast<int>(head.size() + digits.size());
  if (specs.zero && specs.align == align_kind::right && specs.width > width) {
    const int zeros = specs.width - width;
    out.append(head);
    out.append(static_cast<std::size_t>(zeros), '0');
    out.append(digits);
  } else {
    append_padded_text(out, head + digits, width, specs, true);
  }
}

inline void append_escaped_char(std::string& out, char c) {
  switch (c) {
    case '\n': out += "\\n"; return;
    case '\t': out += "\\t"; return;
    case '\r': out += "\\r"; return;
    case '\"': out += "\\\""; return;
    case '\\': out += "\\\\"; return;
    default: break;
  }
  const unsigned char u = static_cast<unsigned char>(c);
  if (u < 0x20 || u == 0x7F) {
    static const char* hex = "0123456789abcdef";
    out += "\\x";
    out.push_back(hex[u >> 4]);
    out.push_back(hex[u & 0xF]);
  } else {
    out.push_back(c);
  }
}

inline void format_string_value(std::string& out, std::string_view s,
                                const format_specs& specs, bool debug) {
  std::string text;
  if (debug) {
    text.push_back('"');
    for (char c : s) append_escaped_char(text, c);
    text.push_back('"');
  } else {
    if (specs.precision >= 0) {
      int used = 0;
      append_display_width_limited(text, s, specs.precision, used);
    } else {
      text = std::string(s);
    }
  }
  append_padded_text(out, text, display_width_of(text), specs, false);
}

// std::to_chars' shortest form uses printf-like %g thresholds.  fmt's default
// format (no type and no precision) instead uses fixed notation for decimal
// exponents in [-4, exp_upper).  Re-layout the shortest digits accordingly.
inline std::string normalize_shortest(std::string raw, int exp_upper) {
  if (raw.empty()) return raw;
  std::size_t epos = raw.find_first_of("eE");
  std::string mant = epos == std::string::npos ? raw : raw.substr(0, epos);
  int exp10 = 0;
  if (epos != std::string::npos) {
    std::size_t p = epos + 1;
    bool neg = false;
    if (p < raw.size() && (raw[p] == '+' || raw[p] == '-')) {
      neg = raw[p] == '-';
      ++p;
    }
    for (; p < raw.size(); ++p) exp10 = exp10 * 10 + (raw[p] - '0');
    if (neg) exp10 = -exp10;
  }
  std::size_t dot = mant.find('.');
  int before = dot == std::string::npos ? static_cast<int>(mant.size())
                                        : static_cast<int>(dot);
  std::string digits;
  for (char c : mant)
    if (c != '.') digits.push_back(c);
  std::size_t lead = 0;
  while (lead + 1 < digits.size() && digits[lead] == '0') ++lead;
  digits.erase(0, lead);
  int decimal_pos = before - static_cast<int>(lead);  // digits before point
  while (digits.size() > 1 && digits.back() == '0') digits.pop_back();
  if (digits == "0") return "0";
  const int exponent = exp10 + decimal_pos - 1;
  if (exponent >= -4 && exponent < exp_upper) {
    if (exponent >= 0) {
      const std::size_t int_digits = static_cast<std::size_t>(exponent + 1);
      if (digits.size() <= int_digits) {
        digits.append(int_digits - digits.size(), '0');
        return digits;
      }
      return digits.substr(0, int_digits) + "." + digits.substr(int_digits);
    }
    return "0." + std::string(static_cast<std::size_t>(-exponent - 1), '0') +
           digits;
  }
  std::string result;
  result.push_back(digits[0]);
  if (digits.size() > 1) {
    result.push_back('.');
    result.append(digits.substr(1));
  }
  result.push_back('e');
  result.push_back(exponent < 0 ? '-' : '+');
  int e = exponent < 0 ? -exponent : exponent;
  std::string es = std::to_string(e);
  if (es.size() < 2) es = "0" + es;
  result += es;
  return result;
}

inline void format_char(std::string& out, char c, const format_specs& specs) {
  if (specs.type == '?' ) {
    std::string s = "'";
    append_escaped_char(s, c);
    s.push_back('\'');
    append_padded_text(out, s, display_width_of(s), specs, false);
  } else if (specs.type == 0 || specs.type == 'c') {
    std::string s(1, c);
    append_padded_text(out, s, 1, specs, false);
  } else {
    arg_view v;
    v.kind = arg_kind::sint;
    v.value.sint = static_cast<unsigned char>(c);
    format_specs copy = specs;
    copy.align = specs.align;
    format_integer(out, v, copy);
  }
}

inline void format_boolean(std::string& out, bool b,
                           const format_specs& specs) {
  if (specs.type == 0 || specs.type == 's') {
    const std::string_view text = b ? "true" : "false";
    append_padded_text(out, text, static_cast<int>(text.size()), specs, false);
  } else {
    arg_view v;
    v.kind = arg_kind::boolean;
    v.value.boolean = b;
    format_integer(out, v, specs);
  }
}

template <typename Real>
void format_floating_impl(std::string& out, Real value,
                          const format_specs& specs) {
  const char type = specs.type;
  const bool upper = type == 'E' || type == 'F' || type == 'G' || type == 'A';
  const bool negative = std::signbit(value);
  const Real magnitude = std::fabs(value);
  const bool nonfinite = !std::isfinite(magnitude);
  const int exp_upper = std::min(16, std::numeric_limits<Real>::digits10 + 1);

  std::string sign;
  if (negative) sign = "-";
  else if (specs.sign == '+') sign = "+";
  else if (specs.sign == ' ') sign = " ";

  std::string body;
  if (std::isnan(magnitude)) {
    body = upper ? "NAN" : "nan";
  } else if (std::isinf(magnitude)) {
    body = upper ? "INF" : "inf";
  } else {
    char buf[512];
    std::to_chars_result r;
    int precision = specs.precision;
    const bool no_type = type == 0;
    bool shortest_default = false;
    if (no_type && precision < 0) {
      r = std::to_chars(buf, buf + sizeof(buf), magnitude);
      shortest_default = true;
    } else if (type == 'f' || type == 'F') {
      if (precision < 0) precision = 6;
      r = std::to_chars(buf, buf + sizeof(buf), magnitude,
                        std::chars_format::fixed, precision);
    } else if (type == 'e' || type == 'E') {
      if (precision < 0) precision = 6;
      r = std::to_chars(buf, buf + sizeof(buf), magnitude,
                        std::chars_format::scientific, precision);
    } else if (type == 'g' || type == 'G' || (no_type && precision >= 0)) {
      if (precision < 0) precision = 6;
      if (precision == 0) precision = 1;
      r = std::to_chars(buf, buf + sizeof(buf), magnitude,
                        std::chars_format::general, precision);
    } else if (type == 'a' || type == 'A') {
      if (precision >= 0) {
        r = std::to_chars(buf, buf + sizeof(buf), magnitude,
                          std::chars_format::hex, precision);
      } else {
        r = std::to_chars(buf, buf + sizeof(buf), magnitude,
                          std::chars_format::hex);
      }
      if (r.ec == std::errc()) {
        body = upper ? "0X" : "0x";
        body.append(buf, static_cast<std::size_t>(r.ptr - buf));
        if (upper) {
          for (char& c : body)
            if (c >= 'a' && c <= 'f') c = static_cast<char>(c - 'a' + 'A');
          for (char& c : body)
            if (c == 'p') c = 'P';
        }
      }
    } else {
      r = std::to_chars(buf, buf + sizeof(buf), magnitude);
    }
    if (body.empty()) {
      if (r.ec != std::errc()) report_error("floating-point formatting failed");
      body.assign(buf, static_cast<std::size_t>(r.ptr - buf));
      if (shortest_default) body = normalize_shortest(body, exp_upper);
      if (upper) {
        for (char& c : body) {
          if (c == 'e') c = 'E';
          if (c == 'p') c = 'P';
          if (c >= 'a' && c <= 'f') c = static_cast<char>(c - 'a' + 'A');
        }
      }
    }
  }

  std::string head = sign + body;
  const int width = display_width_of(head);
  if (specs.zero && specs.align == align_kind::right && specs.width > width) {
    out.append(sign);
    out.append(static_cast<std::size_t>(specs.width - width), '0');
    out.append(body);
  } else {
    append_padded_text(out, head, width, specs, !nonfinite);
  }
}

inline void format_floating(std::string& out, long double value,
                            unsigned char rank, const format_specs& specs) {
  if (rank == 1)
    format_floating_impl<float>(out, static_cast<float>(value), specs);
  else if (rank == 2)
    format_floating_impl<double>(out, static_cast<double>(value), specs);
  else
    format_floating_impl<long double>(out, value, specs);
}

inline void format_builtin(std::string& out, const arg_view& v,
                           const format_specs& specs) {
  switch (v.kind) {
    case arg_kind::sint:
    case arg_kind::uint:
      if (specs.type == 0 || specs.type == 'd' || specs.type == 'x' ||
          specs.type == 'X' || specs.type == 'o' || specs.type == 'b' ||
          specs.type == 'B' || specs.type == 'c') {
        format_integer(out, v, specs);
      } else {
        report_error("invalid format specifier");
      }
      return;
    case arg_kind::character:
      format_char(out, v.value.character, specs);
      return;
    case arg_kind::boolean:
      format_boolean(out, v.value.boolean, specs);
      return;
    case arg_kind::floating:
      format_floating(out, v.value.floating, v.float_rank, specs);
      return;
    case arg_kind::string:
      format_string_value(out, v.value.string, specs, specs.type == '?');
      return;
    case arg_kind::cstring: {
      if (v.value.cstring == nullptr) report_error("string pointer is null");
      if (specs.type == 'p') {
        const std::uintptr_t p =
            reinterpret_cast<std::uintptr_t>(v.value.cstring);
        std::string s = "0x";
        format_unsigned_digits(s, static_cast<unsigned long long>(p), 16, false);
        append_padded_text(out, s, display_width_of(s), specs, true);
        return;
      }
      format_string_value(out, std::string_view(v.value.cstring), specs,
                          specs.type == '?');
      return;
    }
    case arg_kind::pointer: {
      std::string s = "0x";
      format_unsigned_digits(
          s, static_cast<unsigned long long>(
                 reinterpret_cast<std::uintptr_t>(v.value.pointer)),
          16, false);
      append_padded_text(out, s, display_width_of(s), specs, true);
      return;
    }
    default:
      report_error("invalid argument");
  }
}

inline void resolve_dynamic_specs(format_specs& specs,
                                  const args_view& args) {
  for (int which = 0; which < 2; ++which) {
    const int index = which == 0 ? specs.width_index : specs.precision_index;
    if (index < 0) continue;
    const arg_view& v = args.get(index);
    long long value = 0;
    if (v.kind == arg_kind::sint) value = v.value.sint;
    else if (v.kind == arg_kind::uint) {
      if (v.value.uint > static_cast<unsigned long long>(
                             std::numeric_limits<int>::max()))
        report_error("width/precision is out of range");
      value = static_cast<long long>(v.value.uint);
    } else {
      report_error("width/precision is not integer");
    }
    if (value < 0 || value > std::numeric_limits<int>::max())
      report_error("width/precision is out of range");
    if (which == 0) specs.width = static_cast<int>(value);
    else specs.precision = static_cast<int>(value);
  }
}

inline void vformat_to(std::string& out, std::string_view fmt,
                       const args_view& args) {
  runtime_provider p{args};
  std::size_t pos = 0;
  std::size_t literal_start = 0;

  while (pos < fmt.size()) {
    const char c = fmt[pos];
    if (c == '{') {
      if (pos + 1 < fmt.size() && fmt[pos + 1] == '{') {
        out.append(fmt.substr(literal_start, pos - literal_start));
        out.push_back('{');
        pos += 2;
        literal_start = pos;
        continue;
      }
      out.append(fmt.substr(literal_start, pos - literal_start));
      ++pos;
      const int id = parse_arg_id(fmt, pos, p);
      const arg_view& arg = args.get(id);
      format_specs specs;
      if (arg.kind == arg_kind::custom) {
        std::string_view spec;
        if (pos < fmt.size() && fmt[pos] == ':') {
          ++pos;
          const std::size_t end = find_field_end(fmt, pos);
          if (end >= fmt.size()) report_error("unmatched '{' in format string");
          spec = fmt.substr(pos, end - pos);
          pos = end;
        }
        format_context ctx{&out};
        arg.value.custom.format(arg.value.custom.value, spec, ctx);
        if (pos >= fmt.size() || fmt[pos] != '}') report_error("invalid format string");
        ++pos;
      } else {
        if (pos < fmt.size() && fmt[pos] == ':') {
          ++pos;
          parse_specs(fmt, pos, specs, arg.kind, p);
        }
        if (pos >= fmt.size() || fmt[pos] != '}')
          report_error("invalid format string");
        resolve_dynamic_specs(specs, args);
        format_builtin(out, arg, specs);
        ++pos;
      }
      literal_start = pos;
    } else if (c == '}') {
      if (pos + 1 < fmt.size() && fmt[pos + 1] == '}') {
        out.append(fmt.substr(literal_start, pos - literal_start));
        out.push_back('}');
        pos += 2;
        literal_start = pos;
      } else {
        report_error("unmatched '}' in format string");
      }
    } else {
      ++pos;
    }
  }
  out.append(fmt.substr(literal_start));
}

// ---------------------------------------------------------------------------
// Compile-time format plans (mini's low-spec answer to FMT_COMPILE)
// ---------------------------------------------------------------------------

struct compiled_step {
  bool is_field = false;
  std::size_t literal_start = 0;
  std::size_t literal_len = 0;
  int arg_index = -1;
  format_specs specs;
};

struct compiled_plan {
  std::array<compiled_step, 64> steps{};
  std::size_t count = 0;
};

template <typename... Args>
inline constexpr bool has_custom_args =
    ((arg_kind_of<Args>() == arg_kind::custom) || ...);

template <typename... Args>
constexpr auto build_plan(std::string_view fmt) -> compiled_plan {
  compiled_plan plan;
  compile_checker<Args...> checker;
  std::size_t pos = 0;
  std::size_t literal_start = 0;

  auto add_literal = [&](std::size_t start, std::size_t len) {
    if (len == 0) return;
    if (plan.count >= plan.steps.size()) checker.fail("format string is too long");
    compiled_step s;
    s.is_field = false;
    s.literal_start = start;
    s.literal_len = len;
    plan.steps[plan.count++] = s;
  };
  while (pos < fmt.size()) {
    const char c = fmt[pos];
    if (c == '{') {
      if (pos + 1 < fmt.size() && fmt[pos + 1] == '{') {
        add_literal(literal_start, pos - literal_start);
        add_literal(pos + 1, 1);
        pos += 2;
        literal_start = pos;
        continue;
      }
      add_literal(literal_start, pos - literal_start);
      ++pos;
      const int id = parse_arg_id(fmt, pos, checker);
      if (checker.kind_at(id) == arg_kind::custom)
        checker.fail("compiled format supports built-in arguments only");
      format_specs specs;
      if (pos < fmt.size() && fmt[pos] == ':') {
        ++pos;
        parse_specs(fmt, pos, specs, checker.kind_at(id), checker);
      }
      if (pos >= fmt.size() || fmt[pos] != '}')
        checker.fail("invalid format string");
      ++pos;
      if (plan.count >= plan.steps.size()) checker.fail("format string is too long");
      compiled_step s;
      s.is_field = true;
      s.arg_index = id;
      s.specs = specs;
      plan.steps[plan.count++] = s;
      literal_start = pos;
    } else if (c == '}') {
      if (pos + 1 < fmt.size() && fmt[pos + 1] == '}') {
        add_literal(literal_start, pos - literal_start);
        add_literal(pos, 1);
        pos += 2;
        literal_start = pos;
      } else {
        checker.fail("unmatched '}' in format string");
      }
    } else {
      ++pos;
    }
  }
  add_literal(literal_start, pos - literal_start);
  return plan;
}

template <fixed_string Fmt>
struct compiled_format {};

namespace literals {

template <fixed_string Fmt>
consteval auto operator""_mcf() -> compiled_format<Fmt> {
  return {};
}

}  // namespace literals

template <fixed_string Fmt>
auto vformat_compiled_to(std::string& out, const compiled_plan& plan,
                         const args_view& args) -> std::string& {
  for (std::size_t i = 0; i < plan.count; ++i) {
    const compiled_step& step = plan.steps[i];
    if (step.is_field) {
      format_specs specs = step.specs;
      resolve_dynamic_specs(specs, args);
      format_builtin(out, args.get(step.arg_index), specs);
    } else {
      out.append(Fmt.data + step.literal_start, step.literal_len);
    }
  }
  return out;
}

// ---------------------------------------------------------------------------
// Public entry points
// ---------------------------------------------------------------------------

template <typename... Args>
auto format_to(std::string& out, format_string<Args...> fmt, Args&&... args)
    -> std::string& {
  auto store = make_args(args...);
  vformat_to(out, fmt.str, store.view());
  return out;
}

template <typename... Args>
auto format_to(std::string& out, runtime_format_string fmt, Args&&... args)
    -> std::string& {
  auto store = make_args(args...);
  vformat_to(out, fmt.str, store.view());
  return out;
}

template <typename... Args>
auto format(format_string<Args...> fmt, Args&&... args) -> std::string {
  std::string out;
  format_to(out, fmt, std::forward<Args>(args)...);
  return out;
}

template <typename... Args>
auto format(runtime_format_string fmt, Args&&... args) -> std::string {
  std::string out;
  format_to(out, fmt, std::forward<Args>(args)...);
  return out;
}

template <fixed_string Fmt, typename... Args>
auto format_to(std::string& out, compiled_format<Fmt>, Args&&... args)
    -> std::string& {
  auto store = make_args(args...);
  if constexpr (has_runtime_named_args<Args...> || has_custom_args<Args...>) {
    vformat_to(out, std::string_view(Fmt.data, Fmt.size), store.view());
  } else {
    constexpr compiled_plan plan =
        build_plan<Args...>(std::string_view(Fmt.data, Fmt.size));
    vformat_compiled_to<Fmt>(out, plan, store.view());
  }
  return out;
}

template <fixed_string Fmt, typename... Args>
auto format(compiled_format<Fmt>, Args&&... args) -> std::string {
  std::string out;
  format_to(out, compiled_format<Fmt>{}, std::forward<Args>(args)...);
  return out;
}

inline auto vformat(std::string_view pattern, const args_view& args)
    -> std::string {
  std::string out;
  vformat_to(out, pattern, args);
  return out;
}

}  // namespace mini

#endif  // MINI_FMT_HPP
