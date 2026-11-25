#include <fstream>
#include <iostream>
#include <string>
#include <vector>

import compiler.lex;
import compiler.ast;
import compiler.gen;

int main(int argc, char **argv) {
  if (argc < 1) {
    std::cerr << "Failed: requires file argument\n";
    return EXIT_FAILURE;
  }

  std::ifstream source(argv[1]);
  std::string line;
  std::vector<lex::token> source_tokens;
  int line_number = 0;

  while (std::getline(source, line)) {
    line_number++;
    auto lex_result = lex::lex(source_tokens, line, line_number);
    if (!lex_result) {
      switch (lex_result.error()) {
      case lex::error::NUMBER_BEFORE_TEXT:
        std::cerr << "Number before text lex error on line " << line_number
                  << ".\n";
        return EXIT_FAILURE;

      default:
        std::cerr << "Unknown error\n";
        return EXIT_FAILURE;
      }
    }
  }

  while (source_tokens[source_tokens.size() - 1].type == lex::type::NEWLINE)
    source_tokens.pop_back(); // getting rid of last newlines

  // to test lex:
  lex::print_tokens(source_tokens);
  std::cout << '\n';

  ast::ast_node *root = new ast::ast_node{};
  int start = 0;
  while (source_tokens[start].type == lex::type::NEWLINE)
    start++;

  int end = source_tokens.size();
  auto ast_result = ast::generate_ast(root, source_tokens, start, end);

  if (!ast_result) {
    switch (ast_result.error().code) {
    case ast::error_code::UNEXPECTED_TOKEN:
      std::cerr << "Unexpected token on line " << ast_result.error().line
                << '\n';
      break;

    case ast::error_code::UNEXPECTED_EOF:
      std::cerr << "Unexpected ending on line " << ast_result.error().line
                << '\n';
    }

    return EXIT_FAILURE;
  }

  ast::print_ast(root, "");
  // std::cout << '\n';
  //
  // std::vector<std::string> assembly;
  // auto evaluation_result = gen::evaluate(root, assembly);
  //
  // if (!evaluation_result) {
  //   std::cerr << evaluation_result.error() << '\n';
  //   return EXIT_FAILURE;
  // }
  //
  // for (int i = 0; i < assembly.size(); i++)
  //   std::cout << assembly[i] << '\n';

  return EXIT_SUCCESS;
}
