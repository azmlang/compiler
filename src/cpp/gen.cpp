module;
#include <expected>

export module compiler.gen;
import compiler.lex;
import compiler.ast;

export namespace gen {
enum class error_code {};
struct error {
  error_code code;
  int line;
};

std::expected<void, error> evaluate() { return {}; }
} // namespace gen
