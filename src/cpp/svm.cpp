module;
#include "macros.hpp"
#include <expected>
#include <stack>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

export module compiler.svm;
import compiler.lex;
import compiler.ast;

export namespace svm { // static virtual machine
std::unordered_set<std::string> general_registers = {"eax", "ebx", "ecx",
                                                     "edx", "edi", "esi"};
std::unordered_set<std::string> xmm_registers = {
    "xmm0", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "xmm6", "xmm7"};

enum class register_type { UNDEFINED, INT, FLOAT, DYNAMIC };
enum class register_status { USER, COMPILER, BORROWED };

std::unordered_map<std::string, register_type> register_types = {
    {"eax", register_type::UNDEFINED},  {"ebx", register_type::UNDEFINED},
    {"ecx", register_type::UNDEFINED},  {"edx", register_type::UNDEFINED},
    {"edi", register_type::UNDEFINED},  {"esi", register_type::UNDEFINED},
    {"xmm0", register_type::UNDEFINED}, {"xmm1", register_type::UNDEFINED},
    {"xmm2", register_type::UNDEFINED}, {"xmm3", register_type::UNDEFINED},
    {"xmm4", register_type::UNDEFINED}, {"xmm5", register_type::UNDEFINED},
    {"xmm6", register_type::UNDEFINED}, {"xmm7", register_type::UNDEFINED},
};

std::unordered_map<std::string, register_status> register_statuses = {
    {"eax", register_status::COMPILER},  {"ebx", register_status::COMPILER},
    {"ecx", register_status::COMPILER},  {"edx", register_status::COMPILER},
    {"edi", register_status::COMPILER},  {"esi", register_status::COMPILER},
    {"xmm0", register_status::COMPILER}, {"xmm1", register_status::COMPILER},
    {"xmm2", register_status::COMPILER}, {"xmm3", register_status::COMPILER},
    {"xmm4", register_status::COMPILER}, {"xmm5", register_status::COMPILER},
    {"xmm6", register_status::COMPILER}, {"xmm7", register_status::COMPILER},
};

std::stack<std::string> hot_registers = {};

std::unordered_map<std::string, std::string> variable_register_bindings = {};
std::unordered_map<std::string, ast::literal_value> constants = {};

namespace instructions {}

ast::literal_value convert_dot_to_constant(ast::node *root) {
  std::string constant_name = std::get<ast::variable>(root->inside->info).name;

  if (std::holds_alternative<ast::dot>(root->outside->info)) {
    constant_name +=
        "." + std::get<ast::variable>(root->outside->inside->info).name;
    if (std::holds_alternative<ast::variable>(root->outside->outside->info))
      constant_name +=
          "." + std::get<ast::variable>(root->outside->outside->info).name;
  } else {
    constant_name += "." + std::get<ast::variable>(root->outside->info).name;
  }

  return constants[constant_name];
}

std::expected<void, std::string> fill_constants(ast::node *root,
                                                std::string &prefix) {
  if (std::holds_alternative<ast::enum_definition>(root->info)) {
    ast::enum_definition e = std::get<ast::enum_definition>(root->info);
    for (int i = 0; i < e.members.size(); i++) {
      constants[prefix + e.name + "." + e.members[i]] =
          ast::literal_value{lex::type::INT, std::to_string(i)};
    }
    CHECK(fill_constants(root->outside, prefix));
  }

  else if (std::holds_alternative<ast::const_definition>(root->info)) {
    if (!std::holds_alternative<ast::literal_value>(root->inside->info)) {
      return std::unexpected("A constant can only be a literal value");
    }

    constants[prefix + std::get<ast::const_definition>(root->info).name] =
        std::get<ast::literal_value>(root->inside->info);
    CHECK(fill_constants(root->outside, prefix));
  }

  else if (std::holds_alternative<ast::namespace_definition>(root->info)) {
    CHECK(fill_constants(root->outside, prefix));
    prefix += std::get<ast::namespace_definition>(root->info).name + ".";
    CHECK(fill_constants(root->inside, prefix));
  }

  else if (!std::holds_alternative<ast::none>(root->info)) {
    CHECK(fill_constants(root->inside, prefix));
    CHECK(fill_constants(root->outside, prefix));
  }

  return {};
}

std::expected<ast::node *, std::string>
locate_function(ast::node *root, std::string &name,
                std::string &namespace_name) {
  if (std::holds_alternative<ast::none>(root->info)) {
    return std::unexpected("Couldn't find function " + name);
  }

  if (namespace_name != "" &&
      std::holds_alternative<ast::namespace_definition>(root->info) &&
      std::get<ast::namespace_definition>(root->info).name == namespace_name) {
    namespace_name = "";
    return TRY(locate_function(root->inside, name, namespace_name));
  }

  if (!(std::holds_alternative<ast::function_definition>(root->info) &&
        std::get<ast::function_definition>(root->info).name == name)) {
    return TRY(locate_function(root->outside, name, namespace_name));
  }

  return root;
}

register_type to_register_type(std::string type) {
  if (type == "f")
    return register_type::FLOAT;
  else
    return register_type::INT;
}

std::expected<std::string, std::string>
process(ast::node *root, std::vector<std::string> &assembly) {
#define IS(t) auto x = std::get_if<ast::t>(&(root->info))

  if (IS(none)) {
    return {};
  } else if (IS(const_definition)) {
    CHECK(process(root->outside, assembly));
  } else if (IS(variable_definition)) {
    if (!register_types.contains(x->register_name)) {
      return std::unexpected("Unknown register " + x->register_name);
    }

    // Enforce here that every bind needs to be assigned immediately now
    if (std::holds_alternative<ast::none>(root->inside->info)) {
      return std::unexpected(
          "Variables have to be defined at declaration for type inference");
    }

    // figure out type
    ast::node *current = root->inside;
    while (!std::holds_alternative<ast::literal_value>(current->info)) {
      current = current->inside;
    }

    switch (std::get<ast::literal_value>(current->info).type) {
    case lex::type::INT:
      register_types[x->register_name] = register_type::INT;
      break;

    case lex::type::FLOAT:
      register_types[x->register_name] = register_type::FLOAT;
      break;

    default:
      break;
    }

    hot_registers.push(x->register_name);
    std::string value = TRY(process(root->inside, assembly));

    register_statuses[x->register_name] = register_status::USER;
    variable_register_bindings[x->name] = x->register_name;

    if (value != x->register_name) {
      instructions::move(x->register_name, value, assembly);
    }

    CHECK(process(root->outside, assembly));
  } else if (IS(asm_keyword)) {
    std::string instruction = "";

    for (int i = 0; i < x->code.size(); i++) {
      if (x->code[i].type == lex::type::TEXT &&
          variable_register_bindings.contains(x->code[i].value)) {
        instruction += variable_register_bindings[x->code[i].value] + " ";
      } else {
        instruction += x->code[i].value + " ";
      }
    }

    assembly.push_back(instruction);
  } else if (IS(function_call)) {
    std::string fn_name = x->name[0];
    std::string ns_name = "";

    if (x->name.size() > 1) {
      fn_name = x->name[1];
      ns_name = x->name[0];
    }

    ast::node *location = TRY(locate_function(root, fn_name, ns_name));
    auto def = std::get_if<ast::function_definition>(&(location->info));
    auto call = x;

    // the next part should unbind the varaibles names from the function calls,
    // then bind the corresponding names, then once the function is done, unbind
    // those names and rebind the old names

    if (!variable_register_bindings.contains(call->result)) {
      return std::unexpected("Unknown variable " + call->result);
    }

    std::unordered_map<std::string, std::string> saved_vrb =
        variable_register_bindings;
    variable_register_bindings = {};

    std::unordered_map<std::string, ast::literal_value> saved_constants =
        constants;
    constants = {};

    if (ns_name != "") {
      for (const auto &[k, v] : saved_constants) {
        if (k.starts_with(ns_name + ".")) {
          constants[k.substr(ns_name.length() + 1,
                             k.length() - ns_name.length() - 1)] = v;
        }
      }
    } else
      constants = saved_constants;
    // why did i make it like this, this is so dumb
    // whatever

    bool result_types_match = false;

    for (int i = 0; i < def->result.types.size(); i++) {
      if (register_types[saved_vrb[call->result]] ==
          to_register_type(def->result.types[i])) {
        result_types_match = true;
      }
    }

    if (!result_types_match) {
      return std::unexpected("Result types of function " + def->name + ": " +
                             call->result + " and " + def->result.name +
                             " don't match");
    }

    variable_register_bindings[def->result.name] = saved_vrb[call->result];

    if (call->paren_params.size() != def->paren_params.size() ||
        call->brack_params.size() != def->paren_params.size())
      return std::unexpected("Not enough parameters in function call");

    for (int i = 0; i < call->paren_params.size(); i++) {
      if (!saved_vrb.contains(call->paren_params[i])) {
        return std::unexpected("Unknown variable " + call->paren_params[i]);
      }

      bool param_types_match = false;

      for (int j = 0; j < def->paren_params[i].types.size(); j++) {
        if (register_types[saved_vrb[call->paren_params[i]]] ==
            to_register_type(def->paren_params[i].types[j])) {
          param_types_match = true;
        }
      }

      if (!param_types_match) {
        return std::unexpected("Param types of function " + def->name + ": " +
                               call->paren_params[i] + " and " +
                               def->paren_params[i].name + " don't match");
      }

      variable_register_bindings[def->paren_params[i].name] =
          saved_vrb[call->paren_params[i]];
    }
  }

  return std::unexpected("Unsupported language feature");
}

std::expected<std::vector<std::string>, std::string> run(ast::node *root) {
  std::vector<std::string> assembly;
  std::string entry_function_name = "main";
  std::string namespace_name = "";
  ast::node *pc =
      TRY(locate_function(root, entry_function_name,
                          namespace_name)); // program counter / instruction ptr

  std::string prefix = "";
  CHECK(fill_constants(root, prefix));

  pc = pc->inside; // going to the first thing in the main function
  CHECK(process(pc, assembly));

  return assembly;
}
} // namespace svm
