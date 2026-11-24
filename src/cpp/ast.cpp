module;
#include "macros.hpp"
#include <array>
#include <expected>
#include <iostream>
#include <span>
#include <string>
#include <variant>
#include <vector>

export module compiler.ast;
import compiler.lex;

#define DEFINE_VALIDATE_TOKEN                                                  \
  auto validate_token = [&](std::span<const expected_token> valid_tokens) {    \
    return validate_token_template(source_tokens, start, end, valid_tokens);   \
  };

#define CHECK_INT(...)                                                         \
  CHECK(validate_token(ARRAY(                                                  \
      expected_token, {lex::type::INT, ARRAY(std::string, __VA_ARGS__)})));

#define CHECK_FLOAT(...)                                                       \
  CHECK(validate_token(ARRAY(                                                  \
      expected_token, {lex::type::FLOAT, ARRAY(std::string, __VA_ARGS__)})));

#define CHECK_TEXT(...)                                                        \
  CHECK(validate_token(ARRAY(                                                  \
      expected_token, {lex::type::TEXT, ARRAY(std::string, __VA_ARGS__)})));

#define CHECK_SYMBOL(...)                                                      \
  CHECK(validate_token(ARRAY(                                                  \
      expected_token, {lex::type::SYMBOL, ARRAY(std::string, __VA_ARGS__)})));

#define CHECK_IF_NEWLINE                                                       \
  CHECK(validate_token(ARRAY(expected_token, {lex::type::NEWLINE})));

#define CHECK_IF_INT                                                           \
  CHECK(validate_token(ARRAY(expected_token, {lex::type::INT})));

#define CHECK_IF_FLOAT                                                         \
  CHECK(validate_token(ARRAY(expected_token, {lex::type::FLOAT})));

#define CHECK_IF_TEXT                                                          \
  CHECK(validate_token(ARRAY(expected_token, {lex::type::TEXT})));

#define CHECK_IF_SYMBOL                                                        \
  CHECK(validate_token(ARRAY(expected_token, {lex::type::SYMBOL})));

export namespace ast {
enum class error_code { UNEXPECTED_TOKEN, UNEXPECTED_EOF };
struct error {
  error_code code;
  int line;
};

// TODO: unnecessary heap allocs all over this file
// maybe get rid of some of them

struct module_definition {
  std::string name;
  std::string alias;

  bool has_alias;
};

struct requires_definition {
  std::vector<module_definition> includes;
  std::vector<module_definition> imports;
  std::vector<module_definition> inserts;
  std::vector<std::string> links;
};

struct variable_definition {
  std::string name;
  std::string register_name;
};

struct assign {
  std::string name;
};

struct add_assign {
  std::string name;
};

struct sub_assign {
  std::string name;
};

struct mul_assign {
  std::string name;
};

struct div_assign {
  std::string name;
};

struct mod_assign {
  std::string name;
};

struct memory_access {
  std::string type;
}; // memory[inside], outside is none

struct memory_assign {
  std::string type;
};
struct memory_add_assign {
  std::string type;
};
struct memory_sub_assign {
  std::string type;
};
struct memory_mul_assign {
  std::string type;
};
struct memory_div_assign {
  std::string type;
};
struct memory_mod_assign {
  std::string type;
};
struct if_definition {};
struct while_definition {};
// those ^ point to this handler on inside:
struct handler {};

struct const_definition {
  std::string name;
};

struct add {};
struct sub {};
struct mul {};
struct div {};
struct mod {};
struct and_op {};
struct or_op {};

struct interpret {}; // ^ symbol (UNARY OPERATOR)
struct negative {};  // also unary
struct positive {};  // also unary
struct not_op {};    // also unary

// these 3 next ones have no children (no inside and no outside)
struct literal_value {
  std::string value;
};

struct variable { // functions that don't have any params also go here
  std::string name;
};

struct function_call {
  std::string name;
  std::vector<std::string> paren_params;
  std::vector<std::string> brack_params;
};

struct namespace_definition {
  std::string name;
};

struct inline_assembly {
  std::vector<lex::token> code;
};

struct struct_init { // inside doesn't go to anything, only outside
  std::string name;
  std::string struct_name;
  std::string
      var_name; // this is memory[var_name] in e :: engine at memory[...]
                // you can't do operations in the ... in there ^^^^^^^
};

// i changed my mind, no nested structs

// again, functions with no arguments will also go here
struct access { // . symbol for like struct_name.struct_member
  std::string name;
  std::string member_name;
};

struct function_access {
  std::string name;
  std::string member_name;
  std::vector<std::string> paren_params;
  std::vector<std::string> brack_params;
};

struct layered_access {
  std::vector<std::string> layers;
};

struct drop { // -- symbol, no inside
  std::vector<std::string> names;
};

struct drop_all { // -* symbol, no inside
};

struct to_cast {
  std::string name;
  std::string new_type;
};

struct as_cast {
  std::string name;
  std::string new_type;
};

struct param {
  std::string name;
  std::vector<std::string> types;
};

enum class opt_level { NONE, WINDOWED_STOKE, FULL_STOKE };

struct function_definition {
  std::string name;

  std::vector<param> paren_params;
  std::vector<param> brack_params;
  param result;

  opt_level optimization;
};

struct struct_member {
  std::string name;
  std::string type;
};

struct struct_definition {
  std::string name;
  std::vector<struct_member> members;
};

struct union_definition {
  std::string name;
  std::vector<struct_member> members;
};

struct enum_definition {
  std::string name;
  std::vector<std::string> members;
};

struct none {};

using info = std::variant<
    layered_access, function_access, namespace_definition, function_definition,
    struct_definition, union_definition, none, requires_definition,
    variable_definition, assign, add_assign, sub_assign, mul_assign, div_assign,
    mod_assign, memory_assign, memory_access, memory_add_assign,
    memory_sub_assign, memory_mul_assign, memory_div_assign, memory_mod_assign,
    if_definition, while_definition, handler, const_definition, add, sub, mul,
    div, mod, and_op, or_op, interpret, negative, positive, not_op,
    literal_value, variable, function_call, inline_assembly, struct_init,
    access, drop, drop_all, to_cast, as_cast, enum_definition>;

struct ast_node {
  info info;
  ast_node *inside;
  ast_node *outside;
};

struct expected_token {
  lex::type type;
  std::span<const std::string> values;
};

bool str_in(std::span<const std::string> sv, std::string s) {
  for (int i = 0; i < sv.size(); i++) {
    if (sv[i] == s)
      return true;
  }

  return false;
}

std::expected<void, error>
validate_token_template(std::vector<lex::token> &source_tokens, int start,
                        int end, std::span<const expected_token> valid_tokens) {
  if (start >= end) {
    return std::unexpected(
        error{error_code::UNEXPECTED_EOF, source_tokens[end - 1].line});
  }

  for (int i = 0; i < valid_tokens.size(); i++) {
    if (valid_tokens[i].type == source_tokens[start].type) {
      if (valid_tokens[i].values.size() == 0)
        return {};

      for (int j = 0; j < valid_tokens[i].values.size(); j++) {
        if (valid_tokens[i].values[j] == source_tokens[start].value) {
          return {};
        }
      }
    }
  }

  if (valid_tokens.size() == 0)
    return {};

  return std::unexpected(
      error{error_code::UNEXPECTED_TOKEN, source_tokens[start].line});
}

std::expected<void, error> fill_types(std::span<const std::string> end_here,
                                      std::vector<std::string> &types,
                                      std::vector<lex::token> &source_tokens,
                                      int &start, int end) {
  DEFINE_VALIDATE_TOKEN

  while (!str_in(
      end_here,
      source_tokens[start].value)) { // , for fill params, } for result value
    start++;

    CHECK(validate_token(ARRAY(expected_token, {lex::type::TEXT, {}})));
    types.push_back(source_tokens[start].value);

    start++;
    CHECK(validate_token(ARRAY(expected_token, {lex::type::SYMBOL, {}})));
  }

  return {};
}

std::expected<void, error> fill_params(const std::string &end_here,
                                       std::vector<param> &params,
                                       std::vector<lex::token> &source_tokens,
                                       int &start, int end) {
  // start at beginning parenthesis
  while (source_tokens[start].value != end_here) {
    start++;
    param temp;
    if (source_tokens[start].type == lex::type::TEXT) {
      temp.name = source_tokens[start].value;
    } else {
      return std::unexpected(
          error{error_code::UNEXPECTED_TOKEN, source_tokens[start].line});
    }

    start++;

    if (source_tokens[start] == lex::token{lex::type::SYMBOL, ":"}) {
      auto types_are_valid = fill_types(std::array<std::string, 2>{",", ")"},
                                        temp.types, source_tokens, start, end);
      if (!types_are_valid)
        return std::unexpected(types_are_valid.error());
    } else {
      return std::unexpected(
          error{error_code::UNEXPECTED_TOKEN, source_tokens[start].line});
    }

    params.push_back(temp);
    // now start should be on the comma or the parenthesis
  }

  start++;

  // start should be AFTER the closing parenthesis, aka after the end char
  return {};
}

std::expected<function_definition, error>
analyze_fn(std::vector<lex::token> &source_tokens, int &start, int end,
           int &new_end) {
  DEFINE_VALIDATE_TOKEN

  function_definition temp;

  start++;
  CHECK(validate_token(std::to_array<expected_token>({{lex::type::TEXT, {}}})));

  temp.name = source_tokens[start].value;

  start++;
  CHECK(validate_token(std::to_array<expected_token>(
      {{lex::type::SYMBOL,
        std::to_array<std::string>({"!", "!!", "(", "[", "->", "{"})}})));

  if (source_tokens[start].value == "!") {
    temp.optimization = opt_level::WINDOWED_STOKE;
    start++;
    CHECK(validate_token(std::to_array<expected_token>(
        {{lex::type::SYMBOL,
          std::to_array<std::string>({"(", "[", "->", "{"})}})));

  } else if (source_tokens[start].value == "!!") {
    temp.optimization = opt_level::FULL_STOKE;
    start++;
    CHECK(validate_token(std::to_array<expected_token>(
        {{lex::type::SYMBOL,
          std::to_array<std::string>({"(", "[", "->", "{"})}})));
  } else {
    temp.optimization = opt_level::NONE;
  }

  // now we've checked for optimization !'s, we can check for parenthesis and
  // brack arguments, then finally for the function opening curly brace, and
  // set inside_end to the end curly brace

  if (source_tokens[start].value == "(") {
    auto params_are_valid = fill_params(")", temp.paren_params, source_tokens,
                                        start /*this should be a int&*/,
                                        end); // assumes no interfering parens
    if (!params_are_valid) {
      return std::unexpected(params_are_valid.error());
    }

    CHECK(validate_token(std::to_array<expected_token>(
        {{lex::type::SYMBOL, std::to_array<std::string>({"[", "->", "{"})}})));

    // now start should be right after the ending parenthesis, either on
    // bracket or arrow or curly brace
  }

  if (source_tokens[start].value == "[") {
    auto params_are_valid = fill_params("]", temp.brack_params, source_tokens,
                                        start /*this should be a int&*/, end);
    if (!params_are_valid) {
      return std::unexpected(params_are_valid.error());
    }
    CHECK(validate_token(std::to_array<expected_token>(
        {{lex::type::SYMBOL, std::to_array<std::string>({"->", "{"})}})));
  }

  if (source_tokens[start].value == "->") {
    start++;
    CHECK(
        validate_token(std::to_array<expected_token>({{lex::type::TEXT, {}}})));

    temp.result.name = source_tokens[start].value;

    start++;
    CHECK(validate_token(
        ARRAY(expected_token, {lex::type::SYMBOL, ARRAY(std::string, ":")})));

    auto types_are_valid =
        fill_types(std::array<std::string, 1>{"{"}, temp.result.types,
                   source_tokens, start, end);
    if (!types_are_valid) {
      return std::unexpected(types_are_valid.error());
    }
  }

  // now it should be on the brace entering the function
  start++;
  // now we have to figure out how to find new_end here
  int open_brackets = 1;
  for (int i = start; i < end; i++) {
    if (source_tokens[i] == lex::token{lex::type::SYMBOL, "}"}) {
      open_brackets--;
      if (open_brackets == 0) {
        new_end = i;
        break;
      }
    } else if (source_tokens[i] == lex::token{lex::type::SYMBOL, "{"}) {
      open_brackets++;
    }
  }

  if (open_brackets != 0) {
    return std::unexpected(
        error{error_code::UNEXPECTED_EOF, source_tokens[start - 1].line});
    // so that it's the line of the unclosed brace that gets the error
  }

  if (start == end) {
    return std::unexpected(
        error{error_code::UNEXPECTED_TOKEN, source_tokens[end].line});
  }

  return temp;
}

std::expected<struct_definition, error>
analyze_struct(std::vector<lex::token> &source_tokens, int &start, int end,
               int &new_end) {
  DEFINE_VALIDATE_TOKEN

  struct_definition temp;

  start++;

  CHECK(validate_token(std::array<expected_token, 1>{{lex::type::TEXT, {}}}));

  temp.name = source_tokens[start].value;

  start++;
  CHECK(validate_token(std::array<expected_token, 1>{
      {lex::type::SYMBOL, std::array<std::string, 1>{"{"}}}));

  while (true) {
    start++;
    CHECK(validate_token(
        std::array<expected_token, 1>{{lex::type::NEWLINE, {}}}));

    start++;
    CHECK(validate_token(std::to_array<expected_token>(
        {{lex::type::TEXT, {}}, {lex::type::SYMBOL, {}}})));

    if (source_tokens[start] == lex::token{lex::type::SYMBOL, "}"}) {
      break;
    }

    std::string name;
    std::string type;

    name = source_tokens[start].value;

    start++;
    CHECK(validate_token(std::array<expected_token, 1>{
        {lex::type::SYMBOL, std::array<std::string, 1>{":"}}}));

    start++;
    CHECK(validate_token(std::to_array<expected_token>(
        {{lex::type::TEXT, std::to_array<std::string>({"i", "f"})}})));

    type = source_tokens[start].value;

    temp.members.emplace_back(name, type);
  }

  new_end =
      start; // because we want the outside to point to outside the definition
  return temp;
}

std::expected<enum_definition, error>
analyze_enum(std::vector<lex::token> &source_tokens, int &start, int end,
             int &new_end) {
  DEFINE_VALIDATE_TOKEN

  enum_definition temp;

  start++;
  CHECK_IF_TEXT
  temp.name = source_tokens[start].value;

  start++;

  CHECK(validate_token(
      ARRAY(expected_token, {lex::type::SYMBOL, ARRAY(std::string, "{")})));

  start++;
  CHECK_IF_NEWLINE

  while (true) {
    start++;
    CHECK(validate_token(ARRAY(expected_token, {lex::type::TEXT},
                               {lex::type::SYMBOL, ARRAY(std::string, "}")})));

    if (source_tokens[start].value == "}")
      break;

    temp.members.push_back(source_tokens[start].value);

    start++;
    CHECK(validate_token(ARRAY(expected_token, {lex::type::NEWLINE})));
  }
  new_end = start;

  return temp;
}

std::expected<const_definition, error>
analyze_const(std::vector<lex::token> &source_tokens, int &start, int end,
              int &new_end) {
  DEFINE_VALIDATE_TOKEN

  const_definition temp;

  start++;
  CHECK(validate_token(ARRAY(expected_token, {lex::type::TEXT})));

  temp.name = source_tokens[start].value;

  start++;
  CHECK_SYMBOL("=");

  start++; // start should stay here now

  for (new_end = start; new_end < end; new_end++) {
    if (source_tokens[new_end].type == lex::type::NEWLINE) {
      break;
    }
  }

  return temp;
}

std::expected<assign, error>
analyze_assign(std::vector<lex::token> &source_tokens, int &start, int end,
               int &new_end) {
  DEFINE_VALIDATE_TOKEN

  assign temp;

  CHECK(validate_token(ARRAY(expected_token, {lex::type::TEXT})));

  temp.name = source_tokens[start].value;

  start++;
  CHECK_SYMBOL("=");

  start++; // start should stay here now

  for (new_end = start; new_end < end; new_end++) {
    if (source_tokens[new_end].type == lex::type::NEWLINE) {
      break;
    }
  }

  return temp;
}

std::expected<variable_definition, error>
analyze_bind(std::vector<lex::token> &source_tokens, int &start, int end,
             int &new_end, bool &inside_is_expression) {
  DEFINE_VALIDATE_TOKEN

  variable_definition temp;

  CHECK(validate_token(ARRAY(expected_token, {lex::type::TEXT})));

  temp.name = source_tokens[start].value;

  start++;
  CHECK_SYMBOL("::");

  start++;
  CHECK_TEXT("eax", "ebx", "ecx", "edx", "edi", "esi", "xmm0", "xmm1", "xmm2",
             "xmm3", "xmm4", "xmm5", "xmm6",
             "xmm7"); // no stack pointers given to user

  temp.register_name = source_tokens[start].value;

  start++;
  CHECK(validate_token(ARRAY(expected_token, {lex::type::NEWLINE},
                             {lex::type::SYMBOL, ARRAY(std::string, "=")})));

  if (source_tokens[start].value == "=") {
    inside_is_expression = true;
    start++;
    for (new_end = start; new_end < end; new_end++) {
      if (source_tokens[new_end].type == lex::type::NEWLINE) {
        break;
      }
    }
  } else {
    new_end = start;
  }

  return temp;
}

std::expected<mul_assign, error>
analyze_mul_assign(std::vector<lex::token> &source_tokens, int &start, int end,
                   int &new_end) {
  DEFINE_VALIDATE_TOKEN

  mul_assign temp;

  CHECK(validate_token(ARRAY(expected_token, {lex::type::TEXT})));

  temp.name = source_tokens[start].value;

  start++;
  CHECK_SYMBOL("*=");

  start++; // start should stay here now

  for (new_end = start; new_end < end; new_end++) {
    if (source_tokens[new_end].type == lex::type::NEWLINE) {
      break;
    }
  }

  return temp;
}

std::expected<add_assign, error>
analyze_add_assign(std::vector<lex::token> &source_tokens, int &start, int end,
                   int &new_end) {
  DEFINE_VALIDATE_TOKEN

  add_assign temp;

  CHECK(validate_token(ARRAY(expected_token, {lex::type::TEXT})));

  temp.name = source_tokens[start].value;

  start++;
  CHECK_SYMBOL("+=");

  start++; // start should stay here now

  for (new_end = start; new_end < end; new_end++) {
    if (source_tokens[new_end].type == lex::type::NEWLINE) {
      break;
    }
  }

  return temp;
}

std::expected<namespace_definition, error>
analyze_namespace(std::vector<lex::token> &source_tokens, int &start, int end,
                  int &new_end) {

  DEFINE_VALIDATE_TOKEN
  namespace_definition temp;

  start++;
  CHECK_IF_TEXT

  temp.name = source_tokens[start].value;

  start++;
  CHECK_SYMBOL("{");

  start++;

  int open_brackets = 1;
  for (int i = start; i < end; i++) {
    if (source_tokens[i] == lex::token{lex::type::SYMBOL, "}"}) {
      open_brackets--;
      if (open_brackets == 0) {
        new_end = i;
        break;
      }
    } else if (source_tokens[i] == lex::token{lex::type::SYMBOL, "{"}) {
      open_brackets++;
    }
  }

  if (open_brackets != 0) {
    return std::unexpected(
        error{error_code::UNEXPECTED_EOF, source_tokens[start - 1].line});
    // so that it's the line of the unclosed brace that gets the error
  }

  if (start == end) {
    return std::unexpected(
        error{error_code::UNEXPECTED_TOKEN, source_tokens[end].line});
  }

  return temp;
}

std::expected<info, error> analyze(std::vector<lex::token> &source_tokens,
                                   int &start, int end, int &new_end,
                                   bool &inside_is_expression) {
  DEFINE_VALIDATE_TOKEN

  info result;

  // TODO: implement function filling out an ast definition, placing index
  // right after it, and moving new_end to the end of the block

  CHECK(validate_token(std::array<expected_token, 1>{{lex::type::TEXT, {}}}));

  if (source_tokens[start] ==
      lex::token{lex::type::TEXT, "fn"}) { // if its a function def token
    result = TRY(analyze_fn(source_tokens, start, end, new_end));

  } else if (source_tokens[start] == lex::token{lex::type::TEXT, "struct"}) {
    result = TRY(analyze_struct(source_tokens, start, end, new_end));

  } else if (source_tokens[start] == lex::token{lex::type::TEXT, "enum"}) {
    result = TRY(analyze_enum(source_tokens, start, end, new_end));

  } else if (source_tokens[start] == lex::token{lex::type::TEXT, "const"}) {
    inside_is_expression = true;
    result = TRY(analyze_const(source_tokens, start, end, new_end));
  } else if (source_tokens[start] == lex::token{lex::type::TEXT, "ns"}) {
    result = TRY(analyze_namespace(source_tokens, start, end, new_end));
  }

  else {
    start++;
    auto symbols = ARRAY(std::string, "=", "::", "*=", "+=");
    CHECK(validate_token(ARRAY(expected_token, {lex::type::SYMBOL, symbols})));

    if (source_tokens[start].value == "=") {
      start--;
      inside_is_expression = true;
      result = TRY(analyze_assign(source_tokens, start, end, new_end));

    } else if (source_tokens[start].value == "::") {
      start--;
      // pass inside_is_expression into it because it depends
      result = TRY(analyze_bind(source_tokens, start, end, new_end,
                                inside_is_expression));

    } else if (source_tokens[start].value == "*=") {
      start--;
      inside_is_expression = true;
      result = TRY(analyze_mul_assign(source_tokens, start, end, new_end));

    } else if (source_tokens[start].value == "+=") {
      start--;
      inside_is_expression = true;
      result = TRY(analyze_add_assign(source_tokens, start, end, new_end));
    }
  }

  return result;
}

std::expected<void, error>
generate_expression_ast(ast_node *root, std::vector<lex::token> &source_tokens,
                        int start, int end) {
  DEFINE_VALIDATE_TOKEN

  if (start >= end)
    return std::unexpected(
        error{error_code::UNEXPECTED_EOF, source_tokens[start].line});

  // TODO: eventually do pratt parsing here
  // right now im in a rush so im just gonna implement the bare minimimum
  // to get my tests to run

  root->inside = new ast_node{};
  root->outside = new ast_node{};
  ast_node *value = root;

  if (source_tokens[start] == lex::token{lex::type::SYMBOL, "-"}) {
    root->info = negative{};
    value = root->inside;
    start++;

    value->inside = new ast_node{};
    value->outside = new ast_node{};

    root->outside->info = none{};
  }

  value->inside->info = none{};
  value->outside->info = none{};

  if (source_tokens[start].type == lex::type::TEXT) {
    start++;
    if (start == end) {
      value->info = variable{source_tokens[start - 1].value};
    } else if (source_tokens[start] == lex::token{lex::type::SYMBOL, "."}) {
      if (start + 2 < end &&
          source_tokens[start + 2] == lex::token{lex::type::SYMBOL, "("}) {
        value->info = function_access{source_tokens[start - 1].value,
                                      source_tokens[start + 1].value,
                                      {source_tokens[start + 3].value},
                                      {}};

      } else if (start + 2 < end && source_tokens[start + 2] ==
                                        lex::token{lex::type::SYMBOL, "."}) {
        value->info = layered_access{{source_tokens[start - 1].value,
                                      source_tokens[start + 1].value,
                                      source_tokens[start + 3].value}};
      } else
        value->info = access{source_tokens[start - 1].value,
                             source_tokens[start + 1].value};
    }
  } else {
    // in this case it'd be a number
    value->info = literal_value{source_tokens[start].value};
  }

  return {};
}

std::expected<void, error> generate_ast(ast_node *root,
                                        std::vector<lex::token> &source_tokens,
                                        int start, int end) {
  if (start >= end) {
    root->info = none{};
    return {};
  }

  if (source_tokens[start].type == lex::type::NEWLINE) {
    start++;
  }

  if (start >= end) {
    root->info = none{};
    return {};
  }

  int inside_end = 0;
  bool inside_is_expression = false;
  root->info =
      TRY(analyze(source_tokens, start, end, inside_end, inside_is_expression));
  // now start will become the start for the inside

  root->inside = new ast_node{};
  if (inside_is_expression) {
    CHECK(generate_expression_ast(root->inside, source_tokens, start,
                                  inside_end));

  } else
    CHECK(generate_ast(root->inside, source_tokens, start, inside_end));

  root->outside = new ast_node{};
  CHECK(generate_ast(root->outside, source_tokens, inside_end + 1, end));

  return {};
}

void print_ast(ast_node *root, std::string tabs) {

  if (std::holds_alternative<function_definition>(root->info)) {
    function_definition temp = std::get<function_definition>(root->info);
    std::cout << tabs << "Function Definition\n"
              << tabs << "  Name: " << temp.name << '\n';
    std::cout << tabs << "  Parenthesis Parameters: ";
    for (int i = 0; i < temp.paren_params.size(); i++) {
      std::cout << temp.paren_params[i].name << " (";

      for (int j = 0; j < temp.paren_params[i].types.size(); j++) {
        std::cout << temp.paren_params[i].types[j];
        if (j < temp.paren_params[i].types.size() - 1) {
          std::cout << ", ";
        } else {
          std::cout << ")";
        }
      }

      if (i < temp.paren_params.size() - 1) {
        std::cout << ", ";
      }
    }

    std::cout << '\n' << tabs << "  Bracket Parameters: ";
    for (int i = 0; i < temp.brack_params.size(); i++) {
      std::cout << temp.brack_params[i].name << " (";

      for (int j = 0; j < temp.brack_params[i].types.size(); j++) {
        std::cout << temp.brack_params[i].types[j];
        if (j < temp.brack_params[i].types.size() - 1) {
          std::cout << ", ";
        } else {
          std::cout << ")";
        }
      }

      if (i < temp.brack_params.size() - 1) {
        std::cout << ", ";
      }
    }

    std::cout << '\n' << tabs << "  Returning Parameter: ";
    std::cout << temp.result.name << " (";

    for (int j = 0; j < temp.result.types.size(); j++) {
      std::cout << temp.result.types[j];
      if (j < temp.result.types.size() - 1) {
        std::cout << ", ";
      } else {
        std::cout << ")";
      }
    }

    std::cout << '\n' << tabs << "  Optimization Level: ";
    switch (temp.optimization) {
    case opt_level::NONE:
      std::cout << "None";
      break;
    default:
      // NOT HANDLED YET
    }

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<enum_definition>(root->info)) {
    enum_definition temp = std::get<enum_definition>(root->info);
    std::cout << tabs << "Enum Definition\n"
              << tabs << "  Name: " << temp.name << '\n';

    std::cout << tabs << "  Members: ";
    for (int j = 0; j < temp.members.size(); j++) {
      std::cout << temp.members[j];
      if (j < temp.members.size() - 1) {
        std::cout << ", ";
      }
    }

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<const_definition>(root->info)) {
    const_definition temp = std::get<const_definition>(root->info);
    std::cout << tabs << "Constant Definition\n"
              << tabs << "  Name: " << temp.name;

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<namespace_definition>(root->info)) {
    namespace_definition temp = std::get<namespace_definition>(root->info);
    std::cout << tabs << "Namespace Definition\n"
              << tabs << "  Name: " << temp.name;

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<assign>(root->info)) {
    assign temp = std::get<assign>(root->info);
    std::cout << tabs << "Assignment\n" << tabs << "  Name: " << temp.name;

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<mul_assign>(root->info)) {
    mul_assign temp = std::get<mul_assign>(root->info);
    std::cout << tabs << "Multiplication Assignment\n"
              << tabs << "  Name: " << temp.name;

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<add_assign>(root->info)) {
    add_assign temp = std::get<add_assign>(root->info);
    std::cout << tabs << "Addition Assignment\n"
              << tabs << "  Name: " << temp.name;

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<variable_definition>(root->info)) {
    variable_definition temp = std::get<variable_definition>(root->info);
    std::cout << tabs << "Bind\n"
              << tabs << "  Name: " << temp.name << '\n'
              << tabs << "  Register: " << temp.register_name;

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<none>(root->info)) {
  } else if (std::holds_alternative<negative>(root->info)) {
    std::cout << tabs << "Unary Negative";

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<access>(root->info)) {
    access temp = std::get<access>(root->info);
    std::cout << tabs << "Access\n"
              << tabs << "  Upper: " << temp.name << '\n'
              << tabs << "  Lower: " << temp.member_name;

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<function_access>(root->info)) {
    function_access temp = std::get<function_access>(root->info);
    std::cout << tabs << "Function Call Access\n"
              << tabs << "  Upper: " << temp.name << '\n'
              << tabs << "  Lower: " << temp.member_name << '\n'
              << tabs << "  Parenthesis Parameters: ";
    for (int i = 0; i < temp.paren_params.size(); i++) {
      std::cout << temp.paren_params[i];
      if (i < temp.paren_params.size() - 1) {
        std::cout << ", ";
      }
    }

    std::cout << '\n' << tabs << "  Bracket Parameters: ";
    for (int i = 0; i < temp.brack_params.size(); i++) {
      std::cout << temp.brack_params[i];
      if (i < temp.brack_params.size() - 1) {
        std::cout << ", ";
      }
    }

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<layered_access>(root->info)) {
    layered_access temp = std::get<layered_access>(root->info);
    std::cout << tabs << "Layered Access\n"
              << tabs << "  First: " << temp.layers[0] << '\n'
              << tabs << "  Second: " << temp.layers[1] << '\n'
              << tabs << "  Third: " << temp.layers[2];
    // in the current tests, there are only three layers

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));
  } else if (std::holds_alternative<variable>(root->info)) {
    variable temp = std::get<variable>(root->info);
    std::cout << tabs << "Variable\n" << tabs << "  Name: " << temp.name;

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));

  } else if (std::holds_alternative<literal_value>(root->info)) {
    literal_value temp = std::get<literal_value>(root->info);
    std::cout << tabs << "Literal Value\n" << tabs << "  Value: " << temp.value;

    std::cout << "\n\n";
    std::cout << tabs << "[inside]\n";
    print_ast(root->inside, std::string(tabs.size() + 2, ' '));

    std::cout << tabs << "[outside]\n";
    print_ast(root->outside, std::string(tabs.size() + 2, ' '));
  }
  // fn enum const ns assign bind mul_assign add_assign none
}

} // namespace ast
