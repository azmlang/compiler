module;
#include "macros.hpp"
#include <expected>
#include <string>
#include <variant>
#include <vector>

export module compiler.gen;
import compiler.lex;
import compiler.ast;

export namespace gen {
std::expected<ast::ast_node *, std::string>
find_function(ast::ast_node *origin, std::string namespace_name,
              std::string &function_name) {
  while (namespace_name != "") {
    if (std::holds_alternative<ast::namespace_definition>(origin->info)) {
      if (std::get<ast::namespace_definition>(origin->info).name ==
          namespace_name) {
        return find_function(origin->inside, "", function_name);
      }
    }

    if (std::holds_alternative<ast::none>(origin->info)) {
      return std::unexpected("Can't find namespace " + namespace_name);
    }

    origin = origin->outside;
  }

  while (true) {
    if (std::holds_alternative<ast::function_definition>(origin->info)) {
      if (std::get<ast::function_definition>(origin->info).name ==
          function_name) {
        return origin;
      }
    }

    if (std::holds_alternative<ast::none>(origin->info)) {
      return std::unexpected("Can't find function " + function_name);
    }

    origin = origin->outside;
  }
}

std::expected<void, std::string> process(ast::ast_node *origin,
                                         ast::ast_node *current,
                                         std::vector<std::string> &assembly) {
  // this will follow a similar structure to ast::print_ast
  // it will recursively call itself starting with the inside, then the outside
  // if it's none we don't do anything

  return {};
}

std::expected<void, std::string> evaluate(std::string function_name,
                                          ast::ast_node *origin,
                                          std::vector<std::string> &assembly) {
  ast::ast_node *current = TRY(find_function(origin, "", function_name));
  current = current->inside;

  CHECK(process(origin, current, assembly));

  return {};
}
} // namespace gen
