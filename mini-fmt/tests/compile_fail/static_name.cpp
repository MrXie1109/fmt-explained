#include <mini/fmt.hpp>
using namespace mini::literals;
int main(){ auto s = mini::format("{other}", "x"_a = 1); (void)s; }
