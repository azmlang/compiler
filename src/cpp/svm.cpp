module;
#include "macros.hpp"
#include <cctype>
#include <expected>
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

enum class htype { XMM, GEN, LIT, MEM };
enum class type { UNDEFINED, INT, FLOAT, DYNAMIC };

std::unordered_map<std::string, type> register_types = {
    {"eax", type::UNDEFINED},  {"ebx", type::UNDEFINED},
    {"ecx", type::UNDEFINED},  {"edx", type::UNDEFINED},
    {"edi", type::UNDEFINED},  {"esi", type::UNDEFINED},
    {"xmm0", type::UNDEFINED}, {"xmm1", type::UNDEFINED},
    {"xmm2", type::UNDEFINED}, {"xmm3", type::UNDEFINED},
    {"xmm4", type::UNDEFINED}, {"xmm5", type::UNDEFINED},
    {"xmm6", type::UNDEFINED}, {"xmm7", type::UNDEFINED},
};

enum class handler_type { IF, WHILE, NONE };
handler_type current_handler_type = handler_type::NONE;

std::string break_point;
std::string continue_point;
std::string return_point;
ast::node *program_root = nullptr;
int point_number = 0;
// yeah. i call labels points because it sounds cooler
// sue me

std::unordered_map<std::string, std::string> variable_register_bindings = {};
std::unordered_map<std::string, ast::literal_value> constants = {};

struct arg {
  std::string value;
  htype htype; // hardware type
  type type;
};

std::vector<type> stack;
// remember to reset stack after assignments and things

int get_stack_point(std::string &memory_access) {
  // [ebp-4] is the first element
  // [ebp-8] is the second element

  std::string to_return = "";
  for (int i = 0; i < memory_access.length(); i++) {
    if (std::isdigit(memory_access[i])) {
      to_return += memory_access[i];
    }
  }

  return (std::stoi(to_return) / 4) - 1;
}

std::expected<arg, std::string> create_argument(std::string val,
                                                bool must_be_register = false) {
  arg one_arg;
  one_arg.value = val;

  if (general_registers.contains(one_arg.value))
    one_arg.htype = htype::GEN;
  else if (xmm_registers.contains(one_arg.value))
    one_arg.htype = htype::XMM;
  else if (one_arg.value[0] == '[')
    one_arg.htype = htype::MEM;
  else
    one_arg.htype = htype::LIT;

  if (must_be_register) {
    if (one_arg.htype == htype::LIT || one_arg.htype == htype::MEM) {
      return std::unexpected("Can't move into a literal, or this type of "
                             "memory moving is not allowed");
    } else
      one_arg.type = register_types[one_arg.value];

  } else {
    if (one_arg.htype == htype::LIT) {
      one_arg.type = one_arg.value.contains('.') ? type::FLOAT : type::INT;
    } else if (one_arg.htype == htype::MEM) {
      one_arg.type = stack[get_stack_point(one_arg.value)];

    } else
      one_arg.type = register_types[one_arg.value];
  }

  return one_arg;
}

std::string unique_point() {
  return "_internal_point" + std::to_string(point_number++);
}

std::string
get_next_general_register(std::unordered_set<std::string> not_these) {
  for (const auto &r : general_registers) {
    if (!not_these.contains(r)) {
      return r;
    }
  }

  return "";
}

std::string get_next_xmm_register(std::unordered_set<std::string> not_these) {
  for (const auto &r : xmm_registers) {
    if (!not_these.contains(r)) {
      return r;
    }
  }

  return "";
}

// instructions should handle xmm-general-literalrelationships, type checking,
// etc
namespace instructions {
std::expected<void, std::string> move(std::string one, std::string two,
                                      std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, true));
  arg two_arg = TRY(create_argument(two, false));

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      // because xmm0, xmm1, ... 3rd index is where its at
      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  if (one_arg.htype == htype::GEN && two_arg.htype == htype::GEN) {
    assembly.push_back("mov " + one_arg.value + ", " + two_arg.value);
  }

  else if (one_arg.htype == htype::GEN && two_arg.htype == htype::LIT) {
    assembly.push_back("section .data");
    std::string float_point = unique_point();
    assembly.push_back(float_point + " dd " + two_arg.value);
    assembly.push_back("section .text");
    assembly.push_back("mov " + one_arg.value + ", [" + float_point + "]");
  }

  else if (one_arg.htype == htype::GEN && two_arg.htype == htype::XMM) {
    assembly.push_back("vmovd " + one_arg.value + ", " + two_arg.value);
  }

  else if (one_arg.htype == htype::GEN && two_arg.htype == htype::MEM) {
    assembly.push_back("mov " + one_arg.value + ", " + two_arg.value);
  }

  else if (one_arg.htype == htype::XMM && two_arg.htype == htype::LIT) {
    assembly.push_back("section .data");
    std::string float_point = unique_point();
    assembly.push_back(float_point + " dd " + two_arg.value);
    assembly.push_back("section .text");
    assembly.push_back("vmovd " + one_arg.value + ", [" + float_point + "]");
  }

  else if (one_arg.htype == htype::XMM && two_arg.htype == htype::GEN) {
    assembly.push_back("vmovd " + one_arg.value + ", " + two_arg.value);
  }

  else if (one_arg.htype == htype::XMM && two_arg.htype == htype::XMM) {
    assembly.push_back("vmovss " + one_arg.value + ", " + one_arg.value + ", " +
                       two_arg.value);
  }

  else if (one_arg.htype == htype::XMM && two_arg.htype == htype::MEM) {
    assembly.push_back("vmovd " + one_arg.value + ", " + two_arg.value);
  }

  return {};
}

std::expected<std::string, std::string>
add(std::string one, std::string two, std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");
      assembly.push_back("cmp " + op1 + ", 1");
      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
      std::string float_part = unique_point();
      std::string skip_float_part = unique_point();
      assembly.push_back("jne " + float_part);
      // int part
      {
        assembly.push_back("push 0");

        std::string op1 =
            get_next_general_register({one_arg.value, two_arg.value});
        assembly.push_back("push " + op1);
        type op1_original_type = register_types[op1];
        register_types[op1] = type::INT;

        CHECK(move(op1, one_arg.value, assembly));
        std::string op2 =
            get_next_general_register({one_arg.value, two_arg.value, op1});
        assembly.push_back("push " + op2);
        type op2_original_type = register_types[op2];
        register_types[op2] = type::INT;
        CHECK(move(op2, two_arg.value, assembly));

        assembly.push_back("add " + op1 + ", " + op2);
        assembly.push_back("mov " + address + ", " + op1);

        assembly.push_back("pop " + op2);
        assembly.push_back("pop " + op1);
        register_types[op1] = op1_original_type;
        register_types[op2] = op2_original_type;
      }
      assembly.push_back("jmp " + skip_float_part);
      assembly.push_back(float_part + ":");
      // float part
      {
        std::string op1 = get_next_xmm_register({one_arg.value, two_arg.value});
        type op1_original_type = register_types[op1];
        register_types[op1] = type::FLOAT;

        assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                           ", 0b11100001");
        CHECK(move(op1, one_arg.value, assembly));

        std::string op2 =
            get_next_xmm_register({one_arg.value, two_arg.value, op1});
        type op2_original_type = register_types[op2];
        register_types[op2] = type::FLOAT;

        assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                           ", 0b11100001");
        CHECK(move(op2, two_arg.value, assembly));

        assembly.push_back("vaddss " + op1 + ", " + op1 + ", " + op2);

        assembly.push_back("push 0");
        assembly.push_back("vmovd [esp], " + op1);

        assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                           ", 0b11100001");

        assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                           ", 0b11100001");
        register_types[op1] = op1_original_type;
        register_types[op2] = op2_original_type;
      }
      assembly.push_back(skip_float_part + ":");
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  if (one_arg.type == type::DYNAMIC && two_arg.type == type::DYNAMIC) {
    stack.push_back(type::DYNAMIC);
  } else if (one_arg.type == type::FLOAT || two_arg.type == type::FLOAT) {
    std::string op1 = get_next_xmm_register({one_arg.value, two_arg.value});
    type op1_original_type = register_types[op1];
    register_types[op1] = type::FLOAT;

    assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                       ", 0b11100001");
    CHECK(move(op1, one_arg.value, assembly));

    std::string op2 =
        get_next_xmm_register({one_arg.value, two_arg.value, op1});
    type op2_original_type = register_types[op2];
    register_types[op2] = type::FLOAT;

    assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                       ", 0b11100001");
    CHECK(move(op2, two_arg.value, assembly));

    assembly.push_back("vaddss " + op1 + ", " + op1 + ", " + op2);

    assembly.push_back("push 0");
    assembly.push_back("vmovd [esp], " + op1);
    stack.push_back(type::FLOAT);

    assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                       ", 0b11100001");

    assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                       ", 0b11100001");
    register_types[op1] = op1_original_type;
    register_types[op2] = op2_original_type;

  } else if (one_arg.type == type::INT || two_arg.type == type::INT) {
    assembly.push_back("push 0");
    stack.push_back(type::INT);

    std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
    assembly.push_back("push " + op1);
    type op1_original_type = register_types[op1];
    register_types[op1] = type::INT;

    CHECK(move(op1, one_arg.value, assembly));
    std::string op2 =
        get_next_general_register({one_arg.value, two_arg.value, op1});
    assembly.push_back("push " + op2);
    type op2_original_type = register_types[op2];
    register_types[op2] = type::INT;
    CHECK(move(op2, two_arg.value, assembly));

    assembly.push_back("add " + op1 + ", " + op2);
    assembly.push_back("mov " + address + ", " + op1);

    assembly.push_back("pop " + op2);
    assembly.push_back("pop " + op1);
    register_types[op1] = op1_original_type;
    register_types[op2] = op2_original_type;
  }

  return address;
}

std::expected<std::string, std::string>
subtract(std::string one, std::string two, std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");
      assembly.push_back("cmp " + op1 + ", 1");
      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
      std::string float_part = unique_point();
      std::string skip_float_part = unique_point();
      assembly.push_back("jne " + float_part);
      // int part
      {
        assembly.push_back("push 0");

        std::string op1 =
            get_next_general_register({one_arg.value, two_arg.value});
        assembly.push_back("push " + op1);
        type op1_original_type = register_types[op1];
        register_types[op1] = type::INT;

        CHECK(move(op1, one_arg.value, assembly));
        std::string op2 =
            get_next_general_register({one_arg.value, two_arg.value, op1});
        assembly.push_back("push " + op2);
        type op2_original_type = register_types[op2];
        register_types[op2] = type::INT;
        CHECK(move(op2, two_arg.value, assembly));

        assembly.push_back("sub " + op1 + ", " + op2);
        assembly.push_back("mov " + address + ", " + op1);

        assembly.push_back("pop " + op2);
        assembly.push_back("pop " + op1);
        register_types[op1] = op1_original_type;
        register_types[op2] = op2_original_type;
      }
      assembly.push_back("jmp " + skip_float_part);
      assembly.push_back(float_part + ":");
      // float part
      {
        std::string op1 = get_next_xmm_register({one_arg.value, two_arg.value});
        type op1_original_type = register_types[op1];
        register_types[op1] = type::FLOAT;

        assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                           ", 0b11100001");
        CHECK(move(op1, one_arg.value, assembly));

        std::string op2 =
            get_next_xmm_register({one_arg.value, two_arg.value, op1});
        type op2_original_type = register_types[op2];
        register_types[op2] = type::FLOAT;

        assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                           ", 0b11100001");
        CHECK(move(op2, two_arg.value, assembly));

        assembly.push_back("vsubss " + op1 + ", " + op1 + ", " + op2);

        assembly.push_back("push 0");
        assembly.push_back("vmovd [esp], " + op1);

        assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                           ", 0b11100001");

        assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                           ", 0b11100001");
        register_types[op1] = op1_original_type;
        register_types[op2] = op2_original_type;
      }
      assembly.push_back(skip_float_part + ":");
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  if (one_arg.type == type::DYNAMIC && two_arg.type == type::DYNAMIC) {
    stack.push_back(type::DYNAMIC);
  } else if (one_arg.type == type::FLOAT || two_arg.type == type::FLOAT) {
    std::string op1 = get_next_xmm_register({one_arg.value, two_arg.value});
    type op1_original_type = register_types[op1];
    register_types[op1] = type::FLOAT;

    assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                       ", 0b11100001");
    CHECK(move(op1, one_arg.value, assembly));

    std::string op2 =
        get_next_xmm_register({one_arg.value, two_arg.value, op1});
    type op2_original_type = register_types[op2];
    register_types[op2] = type::FLOAT;

    assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                       ", 0b11100001");
    CHECK(move(op2, two_arg.value, assembly));

    assembly.push_back("vsubss " + op1 + ", " + op1 + ", " + op2);

    assembly.push_back("push 0");
    assembly.push_back("vmovd [esp], " + op1);
    stack.push_back(type::FLOAT);

    assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                       ", 0b11100001");

    assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                       ", 0b11100001");
    register_types[op1] = op1_original_type;
    register_types[op2] = op2_original_type;

  } else if (one_arg.type == type::INT || two_arg.type == type::INT) {
    assembly.push_back("push 0");
    stack.push_back(type::INT);

    std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
    assembly.push_back("push " + op1);
    type op1_original_type = register_types[op1];
    register_types[op1] = type::INT;

    CHECK(move(op1, one_arg.value, assembly));
    std::string op2 =
        get_next_general_register({one_arg.value, two_arg.value, op1});
    assembly.push_back("push " + op2);
    type op2_original_type = register_types[op2];
    register_types[op2] = type::INT;
    CHECK(move(op2, two_arg.value, assembly));

    assembly.push_back("sub " + op1 + ", " + op2);
    assembly.push_back("mov " + address + ", " + op1);

    assembly.push_back("pop " + op2);
    assembly.push_back("pop " + op1);
    register_types[op1] = op1_original_type;
    register_types[op2] = op2_original_type;
  }

  return address;
}

std::expected<std::string, std::string>
multiply(std::string one, std::string two, std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");
      assembly.push_back("cmp " + op1 + ", 1");
      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
      std::string float_part = unique_point();
      std::string skip_float_part = unique_point();
      assembly.push_back("jne " + float_part);
      // int part
      {
        assembly.push_back("push 0");

        std::string op1 =
            get_next_general_register({one_arg.value, two_arg.value});
        assembly.push_back("push " + op1);
        type op1_original_type = register_types[op1];
        register_types[op1] = type::INT;

        CHECK(move(op1, one_arg.value, assembly));
        std::string op2 =
            get_next_general_register({one_arg.value, two_arg.value, op1});
        assembly.push_back("push " + op2);
        type op2_original_type = register_types[op2];
        register_types[op2] = type::INT;
        CHECK(move(op2, two_arg.value, assembly));

        assembly.push_back("imul " + op1 + ", " + op2);
        assembly.push_back("mov " + address + ", " + op1);

        assembly.push_back("pop " + op2);
        assembly.push_back("pop " + op1);
        register_types[op1] = op1_original_type;
        register_types[op2] = op2_original_type;
      }
      assembly.push_back("jmp " + skip_float_part);
      assembly.push_back(float_part + ":");
      // float part
      {
        std::string op1 = get_next_xmm_register({one_arg.value, two_arg.value});
        type op1_original_type = register_types[op1];
        register_types[op1] = type::FLOAT;

        assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                           ", 0b11100001");
        CHECK(move(op1, one_arg.value, assembly));

        std::string op2 =
            get_next_xmm_register({one_arg.value, two_arg.value, op1});
        type op2_original_type = register_types[op2];
        register_types[op2] = type::FLOAT;

        assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                           ", 0b11100001");
        CHECK(move(op2, two_arg.value, assembly));

        assembly.push_back("vmulss " + op1 + ", " + op1 + ", " + op2);

        assembly.push_back("push 0");
        assembly.push_back("vmovd [esp], " + op1);

        assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                           ", 0b11100001");

        assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                           ", 0b11100001");
        register_types[op1] = op1_original_type;
        register_types[op2] = op2_original_type;
      }
      assembly.push_back(skip_float_part + ":");
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  if (one_arg.type == type::DYNAMIC && two_arg.type == type::DYNAMIC) {
    stack.push_back(type::DYNAMIC);
  } else if (one_arg.type == type::FLOAT || two_arg.type == type::FLOAT) {
    std::string op1 = get_next_xmm_register({one_arg.value, two_arg.value});
    type op1_original_type = register_types[op1];
    register_types[op1] = type::FLOAT;

    assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                       ", 0b11100001");
    CHECK(move(op1, one_arg.value, assembly));

    std::string op2 =
        get_next_xmm_register({one_arg.value, two_arg.value, op1});
    type op2_original_type = register_types[op2];
    register_types[op2] = type::FLOAT;

    assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                       ", 0b11100001");
    CHECK(move(op2, two_arg.value, assembly));

    assembly.push_back("vmulss " + op1 + ", " + op1 + ", " + op2);

    assembly.push_back("push 0");
    assembly.push_back("vmovd [esp], " + op1);
    stack.push_back(type::FLOAT);

    assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                       ", 0b11100001");

    assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                       ", 0b11100001");
    register_types[op1] = op1_original_type;
    register_types[op2] = op2_original_type;

  } else if (one_arg.type == type::INT || two_arg.type == type::INT) {
    assembly.push_back("push 0");
    stack.push_back(type::INT);

    std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
    assembly.push_back("push " + op1);
    type op1_original_type = register_types[op1];
    register_types[op1] = type::INT;

    CHECK(move(op1, one_arg.value, assembly));
    std::string op2 =
        get_next_general_register({one_arg.value, two_arg.value, op1});
    assembly.push_back("push " + op2);
    type op2_original_type = register_types[op2];
    register_types[op2] = type::INT;
    CHECK(move(op2, two_arg.value, assembly));

    assembly.push_back("imul " + op1 + ", " + op2);
    assembly.push_back("mov " + address + ", " + op1);

    assembly.push_back("pop " + op2);
    assembly.push_back("pop " + op1);
    register_types[op1] = op1_original_type;
    register_types[op2] = op2_original_type;
  }

  return address;
}

std::expected<std::string, std::string>
divide(std::string one, std::string two, std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  if ((one_arg.type == type::DYNAMIC && two_arg.type == type::INT) ||
      (two_arg.type == type::DYNAMIC && one_arg.type == type::INT)) {
    return std::unexpected("INTEGER DIVISION IS NOT SUPPORTED");
  }

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");
      assembly.push_back("cmp " + op1 + ", 1");
      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
      std::string float_part = unique_point();
      std::string skip_float_part = unique_point();
      assembly.push_back("jne " + float_part);
      // int part
      {
        assembly.push_back("jmp crash");
      }
      assembly.push_back("jmp " + skip_float_part);
      assembly.push_back(float_part + ":");
      // float part
      {
        std::string op1 = get_next_xmm_register({one_arg.value, two_arg.value});
        type op1_original_type = register_types[op1];
        register_types[op1] = type::FLOAT;

        assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                           ", 0b11100001");
        CHECK(move(op1, one_arg.value, assembly));

        std::string op2 =
            get_next_xmm_register({one_arg.value, two_arg.value, op1});
        type op2_original_type = register_types[op2];
        register_types[op2] = type::FLOAT;

        assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                           ", 0b11100001");
        CHECK(move(op2, two_arg.value, assembly));

        assembly.push_back("vdivss " + op1 + ", " + op1 + ", " + op2);

        assembly.push_back("push 0");
        assembly.push_back("vmovd [esp], " + op1);

        assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                           ", 0b11100001");

        assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                           ", 0b11100001");
        register_types[op1] = op1_original_type;
        register_types[op2] = op2_original_type;
      }
      assembly.push_back(skip_float_part + ":");
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  if (one_arg.type == type::DYNAMIC && two_arg.type == type::DYNAMIC) {
    stack.push_back(type::FLOAT);
  } else if (one_arg.type == type::FLOAT || two_arg.type == type::FLOAT) {
    std::string op1 = get_next_xmm_register({one_arg.value, two_arg.value});
    type op1_original_type = register_types[op1];
    register_types[op1] = type::FLOAT;

    assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                       ", 0b11100001");
    CHECK(move(op1, one_arg.value, assembly));

    std::string op2 =
        get_next_xmm_register({one_arg.value, two_arg.value, op1});
    type op2_original_type = register_types[op2];
    register_types[op2] = type::FLOAT;

    assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                       ", 0b11100001");
    CHECK(move(op2, two_arg.value, assembly));

    assembly.push_back("vdivss " + op1 + ", " + op1 + ", " + op2);

    assembly.push_back("push 0");
    assembly.push_back("vmovd [esp], " + op1);
    stack.push_back(type::FLOAT);

    assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                       ", 0b11100001");

    assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                       ", 0b11100001");
    register_types[op1] = op1_original_type;
    register_types[op2] = op2_original_type;

  } else if (one_arg.type == type::INT) {
    return std::unexpected("INTEGER DIVISION IS NOT SUPPORTED");
  }

  return address;
}

std::expected<std::string, std::string>
mod(std::string one, std::string two, std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";

  if (one_arg.type == type::FLOAT) {
    return std::unexpected("FLOAT MOD IS NOT SUPPORTED");
  } else if (one_arg.type == type::INT) {
    return std::unexpected("BECAUSE INT DIVISION ISNT SUPPORTED, INT MOD ALSO "
                           "ISNT SUPPORTED. LOL");
  }

  return address;
}

std::expected<void, std::string>
clear_stack(std::vector<std::string> &assembly) {
  assembly.push_back("mov esp, ebp");

  return {};
}

std::expected<void, std::string>
create_point(std::string point_string, std::vector<std::string> &assembly) {
  assembly.push_back(point_string + ":");

  return {};
}

std::expected<std::string, std::string>
negative(std::string one, std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = arg{"-1", htype::LIT, one_arg.type};

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";

  if (one_arg.type == type::DYNAMIC) {
    std::string op1 = get_next_general_register({one_arg.value});
    assembly.push_back("push " + op1);
    type op1_original_type = register_types[op1];
    register_types[op1] = type::INT;

    assembly.push_back("mov " + op1 + ", [register_types + " +
                       one_arg.value[3] + "]");
    assembly.push_back("cmp " + op1 + ", 1");
    assembly.push_back("pop " + op1);
    register_types[op1] = op1_original_type;

    std::string float_part = unique_point();
    std::string skip_float_part = unique_point();
    assembly.push_back("jne " + float_part);
    // int part
    {
      assembly.push_back("push 0");

      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      CHECK(move(op1, one_arg.value, assembly));
      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;
      CHECK(move(op2, two_arg.value, assembly));

      assembly.push_back("imul " + op1 + ", " + op2);
      assembly.push_back("mov " + address + ", " + op1);

      assembly.push_back("pop " + op2);
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
      register_types[op2] = op2_original_type;
    }
    assembly.push_back("jmp " + skip_float_part);
    assembly.push_back(float_part + ":");
    // float part
    {
      std::string op1 = get_next_xmm_register({one_arg.value, two_arg.value});
      type op1_original_type = register_types[op1];
      register_types[op1] = type::FLOAT;

      assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                         ", 0b11100001");
      CHECK(move(op1, one_arg.value, assembly));

      std::string op2 =
          get_next_xmm_register({one_arg.value, two_arg.value, op1});
      type op2_original_type = register_types[op2];
      register_types[op2] = type::FLOAT;

      assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                         ", 0b11100001");
      CHECK(move(op2, "-1.0", assembly));

      assembly.push_back("vmulss " + op1 + ", " + op1 + ", " + op2);

      assembly.push_back("push 0");
      assembly.push_back("vmovd [esp], " + op1);

      assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                         ", 0b11100001");

      assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                         ", 0b11100001");
      register_types[op1] = op1_original_type;
      register_types[op2] = op2_original_type;
    }
    assembly.push_back(skip_float_part + ":");
    stack.push_back(type::DYNAMIC);
  } else if (one_arg.type == type::FLOAT) {
    std::string op1 = get_next_xmm_register({one_arg.value, two_arg.value});
    type op1_original_type = register_types[op1];
    register_types[op1] = type::FLOAT;

    assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                       ", 0b11100001");
    CHECK(move(op1, one_arg.value, assembly));

    std::string op2 =
        get_next_xmm_register({one_arg.value, two_arg.value, op1});
    type op2_original_type = register_types[op2];
    register_types[op2] = type::FLOAT;

    assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                       ", 0b11100001");
    CHECK(move(op2, "-1.0", assembly));

    assembly.push_back("vmulss " + op1 + ", " + op1 + ", " + op2);

    assembly.push_back("push 0");
    assembly.push_back("vmovd [esp], " + op1);
    stack.push_back(type::FLOAT);

    assembly.push_back("vshufps " + op1 + ", " + op1 + ", " + op1 +
                       ", 0b11100001");

    assembly.push_back("vshufps " + op2 + ", " + op2 + ", " + op2 +
                       ", 0b11100001");
    register_types[op1] = op1_original_type;
    register_types[op2] = op2_original_type;

  } else if (one_arg.type == type::INT) {
    assembly.push_back("push 0");
    stack.push_back(type::INT);

    std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
    assembly.push_back("push " + op1);
    type op1_original_type = register_types[op1];
    register_types[op1] = type::INT;

    CHECK(move(op1, one_arg.value, assembly));
    std::string op2 =
        get_next_general_register({one_arg.value, two_arg.value, op1});
    assembly.push_back("push " + op2);
    type op2_original_type = register_types[op2];
    register_types[op2] = type::INT;
    CHECK(move(op2, two_arg.value, assembly));

    assembly.push_back("imul " + op1 + ", " + op2);
    assembly.push_back("mov " + address + ", " + op1);

    assembly.push_back("pop " + op2);
    assembly.push_back("pop " + op1);
    register_types[op1] = op1_original_type;
    register_types[op2] = op2_original_type;
  }

  return address;
}

std::expected<void, std::string>
unconditional_jump(std::string point_string,
                   std::vector<std::string> &assembly) {
  assembly.push_back("jmp " + point_string);

  return {};
}

std::expected<void, std::string>
jump_equals(std::string point_string, std::string o1, std::string o2,
            std::vector<std::string> &assembly) {
  assembly.push_back("cmp " + o1 + ", " + o2);
  assembly.push_back("je " + point_string);

  return {};
}

std::expected<std::string, std::string>
and_op(std::string one, std::string two, std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";
  assembly.push_back("push 0");
  stack.push_back(type::INT);

  std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
  assembly.push_back("push " + op1);
  type op1_original_type = register_types[op1];
  register_types[op1] = (one_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::INT;
  auto _mv1 = move(op1, one_arg.value, assembly);
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::DYNAMIC;
  CHECK(_mv1);
  std::string op2 =
      get_next_general_register({one_arg.value, two_arg.value, op1});
  assembly.push_back("push " + op2);
  type op2_original_type = register_types[op2];
  register_types[op2] = (two_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::INT;
  auto _mv2 = move(op2, two_arg.value, assembly);
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::DYNAMIC;
  CHECK(_mv2);

  std::string test = unique_point();
  std::string skip = unique_point();
  assembly.push_back("cmp " + op1 + ", 0");
  assembly.push_back("je " + test);
  assembly.push_back("cmp " + op2 + ", 0");
  assembly.push_back("je " + test);

  assembly.push_back("mov " + address + ", 1");
  CHECK(unconditional_jump(skip, assembly));

  CHECK(create_point(test, assembly));
  assembly.push_back("mov " + address + ", 0");
  CHECK(create_point(skip, assembly));

  assembly.push_back("pop " + op2);
  assembly.push_back("pop " + op1);
  register_types[op1] = op1_original_type;
  register_types[op2] = op2_original_type;

  return address;
}

std::expected<std::string, std::string>
or_op(std::string one, std::string two, std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");
      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";
  assembly.push_back("push 0");
  stack.push_back(type::INT);

  std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
  assembly.push_back("push " + op1);
  type op1_original_type = register_types[op1];
  register_types[op1] = (one_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::INT;
  auto _mv1 = move(op1, one_arg.value, assembly);
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::DYNAMIC;
  CHECK(_mv1);
  std::string op2 =
      get_next_general_register({one_arg.value, two_arg.value, op1});
  assembly.push_back("push " + op2);
  type op2_original_type = register_types[op2];
  register_types[op2] = (two_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::INT;
  auto _mv2 = move(op2, two_arg.value, assembly);
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::DYNAMIC;
  CHECK(_mv2);

  std::string test = unique_point();
  std::string skip = unique_point();
  assembly.push_back("cmp " + op1 + ", 0");
  assembly.push_back("jne " + test);
  assembly.push_back("cmp " + op2 + ", 0");
  assembly.push_back("jne " + test);

  assembly.push_back("mov " + address + ", 0");
  CHECK(unconditional_jump(skip, assembly));

  CHECK(create_point(test, assembly));
  assembly.push_back("mov " + address + ", 1");
  CHECK(create_point(skip, assembly));

  assembly.push_back("pop " + op2);
  assembly.push_back("pop " + op1);
  register_types[op1] = op1_original_type;
  register_types[op2] = op2_original_type;

  return address;
}

std::expected<std::string, std::string>
not_op(std::string one, std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";
  assembly.push_back("push 0");
  stack.push_back(type::INT);

  std::string op1 = get_next_general_register({one_arg.value});
  assembly.push_back("push " + op1);
  type op1_original_type = register_types[op1];
  register_types[op1] = (one_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::INT;
  auto _mv1 = move(op1, one_arg.value, assembly);
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::DYNAMIC;
  CHECK(_mv1);
  std::string test = unique_point();
  std::string skip = unique_point();
  assembly.push_back("cmp " + op1 + ", 0");
  assembly.push_back("je " + test);

  assembly.push_back("mov " + address + ", 0");
  CHECK(unconditional_jump(skip, assembly));

  CHECK(create_point(test, assembly));
  assembly.push_back("mov " + address + ", 1");
  CHECK(create_point(skip, assembly));

  assembly.push_back("pop " + op1);
  register_types[op1] = op1_original_type;

  return address;
}

std::expected<std::string, std::string>
greater_than(std::string one, std::string two,
             std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");
      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";
  assembly.push_back("push 0");
  stack.push_back(type::INT);

  std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
  assembly.push_back("push " + op1);
  type op1_original_type = register_types[op1];
  register_types[op1] = (one_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::INT;
  auto _mv1 = move(op1, one_arg.value, assembly);
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::DYNAMIC;
  CHECK(_mv1);
  std::string op2 =
      get_next_general_register({one_arg.value, two_arg.value, op1});
  assembly.push_back("push " + op2);
  type op2_original_type = register_types[op2];
  register_types[op2] = (two_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::INT;
  auto _mv2 = move(op2, two_arg.value, assembly);
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::DYNAMIC;
  CHECK(_mv2);

  std::string test = unique_point();
  std::string skip = unique_point();
  assembly.push_back("cmp " + op1 + ", " + op2);
  assembly.push_back("jg " + test);

  assembly.push_back("mov " + address + ", 0");
  CHECK(unconditional_jump(skip, assembly));

  CHECK(create_point(test, assembly));
  assembly.push_back("mov " + address + ", 1");
  CHECK(create_point(skip, assembly));

  assembly.push_back("pop " + op2);
  assembly.push_back("pop " + op1);
  register_types[op1] = op1_original_type;
  register_types[op2] = op2_original_type;

  return address;
}

std::expected<std::string, std::string>
less_than(std::string one, std::string two,
          std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");
      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";
  assembly.push_back("push 0");
  stack.push_back(type::INT);

  std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
  assembly.push_back("push " + op1);
  type op1_original_type = register_types[op1];
  register_types[op1] = (one_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::INT;
  auto _mv1 = move(op1, one_arg.value, assembly);
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::DYNAMIC;
  CHECK(_mv1);
  std::string op2 =
      get_next_general_register({one_arg.value, two_arg.value, op1});
  assembly.push_back("push " + op2);
  type op2_original_type = register_types[op2];
  register_types[op2] = (two_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::INT;
  auto _mv2 = move(op2, two_arg.value, assembly);
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::DYNAMIC;
  CHECK(_mv2);

  std::string test = unique_point();
  std::string skip = unique_point();
  assembly.push_back("cmp " + op1 + ", " + op2);
  assembly.push_back("jl " + test);

  assembly.push_back("mov " + address + ", 0");
  CHECK(unconditional_jump(skip, assembly));

  CHECK(create_point(test, assembly));
  assembly.push_back("mov " + address + ", 1");
  CHECK(create_point(skip, assembly));

  assembly.push_back("pop " + op2);
  assembly.push_back("pop " + op1);
  register_types[op1] = op1_original_type;
  register_types[op2] = op2_original_type;

  return address;
}

std::expected<std::string, std::string>
equal(std::string one, std::string two, std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");
      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";
  assembly.push_back("push 0");
  stack.push_back(type::INT);

  std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
  assembly.push_back("push " + op1);
  type op1_original_type = register_types[op1];
  register_types[op1] = (one_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::INT;
  auto _mv1 = move(op1, one_arg.value, assembly);
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::DYNAMIC;
  CHECK(_mv1);
  std::string op2 =
      get_next_general_register({one_arg.value, two_arg.value, op1});
  assembly.push_back("push " + op2);
  type op2_original_type = register_types[op2];
  register_types[op2] = (two_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::INT;
  auto _mv2 = move(op2, two_arg.value, assembly);
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::DYNAMIC;
  CHECK(_mv2);

  std::string test = unique_point();
  std::string skip = unique_point();
  assembly.push_back("cmp " + op1 + ", " + op2);
  assembly.push_back("je " + test);

  assembly.push_back("mov " + address + ", 0");
  CHECK(unconditional_jump(skip, assembly));

  CHECK(create_point(test, assembly));
  assembly.push_back("mov " + address + ", 1");
  CHECK(create_point(skip, assembly));

  assembly.push_back("pop " + op2);
  assembly.push_back("pop " + op1);
  register_types[op1] = op1_original_type;
  register_types[op2] = op2_original_type;

  return address;
}
std::expected<std::string, std::string>
not_equal(std::string one, std::string two,
          std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");
      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";
  assembly.push_back("push 0");
  stack.push_back(type::INT);

  std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
  assembly.push_back("push " + op1);
  type op1_original_type = register_types[op1];
  register_types[op1] = (one_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::INT;
  auto _mv1 = move(op1, one_arg.value, assembly);
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::DYNAMIC;
  CHECK(_mv1);
  std::string op2 =
      get_next_general_register({one_arg.value, two_arg.value, op1});
  assembly.push_back("push " + op2);
  type op2_original_type = register_types[op2];
  register_types[op2] = (two_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::INT;
  auto _mv2 = move(op2, two_arg.value, assembly);
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::DYNAMIC;
  CHECK(_mv2);

  std::string test = unique_point();
  std::string skip = unique_point();
  assembly.push_back("cmp " + op1 + ", " + op2);
  assembly.push_back("jne " + test);

  assembly.push_back("mov " + address + ", 0");
  CHECK(unconditional_jump(skip, assembly));

  CHECK(create_point(test, assembly));
  assembly.push_back("mov " + address + ", 1");
  CHECK(create_point(skip, assembly));

  assembly.push_back("pop " + op2);
  assembly.push_back("pop " + op1);
  register_types[op1] = op1_original_type;
  register_types[op2] = op2_original_type;

  return address;
}

std::expected<std::string, std::string>
greater_equal(std::string one, std::string two,
              std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");
      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";
  assembly.push_back("push 0");
  stack.push_back(type::INT);

  std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
  assembly.push_back("push " + op1);
  type op1_original_type = register_types[op1];
  register_types[op1] = (one_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::INT;
  auto _mv1 = move(op1, one_arg.value, assembly);
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::DYNAMIC;
  CHECK(_mv1);
  std::string op2 =
      get_next_general_register({one_arg.value, two_arg.value, op1});
  assembly.push_back("push " + op2);
  type op2_original_type = register_types[op2];
  register_types[op2] = (two_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::INT;
  auto _mv2 = move(op2, two_arg.value, assembly);
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::DYNAMIC;
  CHECK(_mv2);

  std::string test = unique_point();
  std::string skip = unique_point();
  assembly.push_back("cmp " + op1 + ", " + op2);
  assembly.push_back("jge " + test);

  assembly.push_back("mov " + address + ", 0");
  CHECK(unconditional_jump(skip, assembly));

  CHECK(create_point(test, assembly));
  assembly.push_back("mov " + address + ", 1");
  CHECK(create_point(skip, assembly));

  assembly.push_back("pop " + op2);
  assembly.push_back("pop " + op1);
  register_types[op1] = op1_original_type;
  register_types[op2] = op2_original_type;

  return address;
}
std::expected<std::string, std::string>
less_equal(std::string one, std::string two,
           std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, false));
  arg two_arg = TRY(create_argument(two, false));

  if (one_arg.type == type::DYNAMIC) {
    if (two_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (two_arg.type == type::DYNAMIC) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      std::string op2 =
          get_next_general_register({one_arg.value, two_arg.value, op1});
      assembly.push_back("push " + op2);
      type op2_original_type = register_types[op2];
      register_types[op2] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         one_arg.value[3] + "]");
      assembly.push_back("mov " + op2 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", " + op2);
      assembly.push_back("jne crash");
      assembly.push_back("pop " + op2);
      register_types[op2] = op2_original_type;
      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }
  } else if (two_arg.type == type::DYNAMIC) {
    if (one_arg.type == type::INT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 1"); // 1 means int
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    } else if (one_arg.type == type::FLOAT) {
      std::string op1 =
          get_next_general_register({one_arg.value, two_arg.value});
      assembly.push_back("push " + op1);
      type op1_original_type = register_types[op1];
      register_types[op1] = type::INT;

      assembly.push_back("mov " + op1 + ", [register_types + " +
                         two_arg.value[3] + "]");
      assembly.push_back("cmp " + op1 + ", 2"); // 2 means float
      assembly.push_back("jne crash");

      assembly.push_back("pop " + op1);
      register_types[op1] = op1_original_type;
    }

  } else if (one_arg.type != two_arg.type) {
    return std::unexpected("Type mismatch");
  }

  std::string address = "[ebp-" + std::to_string((stack.size() + 1) * 4) + "]";
  assembly.push_back("push 0");
  stack.push_back(type::INT);

  std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
  assembly.push_back("push " + op1);
  type op1_original_type = register_types[op1];
  register_types[op1] = (one_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::INT;
  auto _mv1 = move(op1, one_arg.value, assembly);
  if (one_arg.type == type::DYNAMIC)
    register_types[one_arg.value] = type::DYNAMIC;
  CHECK(_mv1);
  std::string op2 =
      get_next_general_register({one_arg.value, two_arg.value, op1});
  assembly.push_back("push " + op2);
  type op2_original_type = register_types[op2];
  register_types[op2] = (two_arg.type == type::FLOAT) ? type::FLOAT : type::INT;
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::INT;
  auto _mv2 = move(op2, two_arg.value, assembly);
  if (two_arg.type == type::DYNAMIC)
    register_types[two_arg.value] = type::DYNAMIC;
  CHECK(_mv2);

  std::string test = unique_point();
  std::string skip = unique_point();
  assembly.push_back("cmp " + op1 + ", " + op2);
  assembly.push_back("jle " + test);

  assembly.push_back("mov " + address + ", 0");
  CHECK(unconditional_jump(skip, assembly));

  CHECK(create_point(test, assembly));
  assembly.push_back("mov " + address + ", 1");
  CHECK(create_point(skip, assembly));

  assembly.push_back("pop " + op2);
  assembly.push_back("pop " + op1);
  register_types[op1] = op1_original_type;
  register_types[op2] = op2_original_type;

  return address;
}

std::expected<void, std::string>
cast_to_float(std::string reg_name, std::vector<std::string> &assembly) {
  if (reg_name[0] != 'x') {
    return std::unexpected("XMM registers are the only legal registers in this "
                           "language that can be cast");
  }
  if (register_types[reg_name] == type::DYNAMIC) {
    std::string op1 = get_next_general_register({reg_name, reg_name});
    assembly.push_back("push " + op1);
    type op1_original_type = register_types[op1];
    register_types[op1] = type::INT;

    assembly.push_back("mov " + op1 + ", 2");
    assembly.push_back("mov [register_types + " + reg_name.substr(3, 1) +
                       "], " + op1);

    assembly.push_back("pop " + op1);
    register_types[op1] = op1_original_type;
  }

  assembly.push_back("vcvtdq2ps " + reg_name + ", " + reg_name);

  return {};
}

std::expected<void, std::string>
cast_to_int(std::string reg_name, std::vector<std::string> &assembly) {
  if (reg_name[0] != 'x') {
    return std::unexpected("XMM registers are the only legal registers in this "
                           "language that can be cast");
  }
  if (register_types[reg_name] == type::DYNAMIC) {
    std::string op1 = get_next_general_register({reg_name, reg_name});
    assembly.push_back("push " + op1);
    type op1_original_type = register_types[op1];
    register_types[op1] = type::INT;

    assembly.push_back("mov " + op1 + ", 1");
    assembly.push_back("mov [register_types + " + reg_name.substr(3, 1) +
                       "], " + op1);

    assembly.push_back("pop " + op1);
    register_types[op1] = op1_original_type;
  }

  assembly.push_back("vcvttps2dq " + reg_name + ", " + reg_name);

  return {};
}

std::expected<void, std::string>
extract_from_memory_at_offset(std::string one, std::string two,
                              std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, true));
  arg two_arg = TRY(create_argument(two, false));

  assembly.push_back("mov " + one_arg.value + ", _azm_memory");
  assembly.push_back("sub " + one_arg.value + ", " + two_arg.value);
  assembly.push_back("mov " + one_arg.value + ", [" + one_arg.value + "]");

  return {};
}

std::expected<void, std::string>
inject_into_memory_at_offset(std::string one, std::string two,
                             std::vector<std::string> &assembly) {
  arg one_arg = TRY(create_argument(one, true));
  arg two_arg = TRY(create_argument(two, false));

  std::string op1 = get_next_general_register({one_arg.value, two_arg.value});
  assembly.push_back("push " + op1);
  type op1_original_type = register_types[op1];
  register_types[op1] = type::INT;

  assembly.push_back("mov " + op1 + ", _azm_memory");
  assembly.push_back("sub " + op1 + ", " + two_arg.value);
  assembly.push_back("mov [" + op1 + "], " + one_arg.value);

  assembly.push_back("pop " + op1);
  register_types[op1] = op1_original_type;

  return {};
}

} // namespace instructions

std::string get_dot_name(ast::node *n) {
  if (std::holds_alternative<ast::variable>(n->info))
    return std::get<ast::variable>(n->info).name;
  if (std::holds_alternative<ast::dot>(n->info))
    return get_dot_name(n->inside) + "." + get_dot_name(n->outside);
  return "";
}

ast::literal_value convert_dot_to_constant(ast::node *root) {
  return constants[get_dot_name(root)];
}

std::expected<void, std::string> fill_constants(ast::node *root,
                                                std::string prefix) {
  if (!root)
    return {};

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
                std::string namespace_name) {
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

type to_register_type(std::string type) {
  if (type == "f")
    return type::FLOAT;
  else
    return type::INT;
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
    while (current &&
           !std::holds_alternative<ast::literal_value>(current->info) &&
           !std::holds_alternative<ast::dot>(current->info) &&
           !std::holds_alternative<ast::variable>(current->info)) {
      current = current->inside;
    }

    if (current && std::holds_alternative<ast::dot>(current->info)) {
      switch (convert_dot_to_constant(current).type) {
      case lex::type::INT:
        register_types[x->register_name] = type::INT;
        break;
      case lex::type::FLOAT:
        register_types[x->register_name] = type::FLOAT;
        break;
      default:
        break;
      }
    } else if (current &&
               std::holds_alternative<ast::variable>(current->info)) {
      std::string vname = std::get<ast::variable>(current->info).name;
      if (variable_register_bindings.contains(vname)) {
        register_types[x->register_name] =
            register_types[variable_register_bindings[vname]];
      } else if (constants.contains(vname)) {
        register_types[x->register_name] =
            constants[vname].type == lex::type::FLOAT ? type::FLOAT : type::INT;
      }
    } else if (current) {
      switch (std::get<ast::literal_value>(current->info).type) {
      case lex::type::INT:
        register_types[x->register_name] = type::INT;
        break;

      case lex::type::FLOAT:
        register_types[x->register_name] = type::FLOAT;
        break;

      default:
        break;
      }
    }

    std::string value = TRY(process(root->inside, assembly));

    variable_register_bindings[x->name] = x->register_name;

    if (value != x->register_name) {
      CHECK(instructions::move(x->register_name, value, assembly));
    }
    CHECK(instructions::clear_stack(assembly));
    stack = {};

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
    CHECK(process(root->outside, assembly));
  } else if (IS(function_call)) {
    std::string fn_name = x->name[0];
    std::string ns_name = "";

    if (x->name.size() > 1) {
      fn_name = x->name[1];
      ns_name = x->name[0];
    }

    ast::node *location = TRY(locate_function(program_root, fn_name, ns_name));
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
        call->brack_params.size() != def->brack_params.size())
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

    std::string saved_return_point = return_point;
    return_point = unique_point();
    CHECK(process(location->inside, assembly));
    CHECK(instructions::create_point(return_point, assembly));

    // now to unroll everything
    variable_register_bindings = saved_vrb;
    constants = saved_constants;
    return_point = saved_return_point;

    CHECK(process(root->outside, assembly));

  } else if (IS(return_keyword)) {
    CHECK(instructions::unconditional_jump(return_point, assembly));
    CHECK(process(root->outside, assembly));

  } else if (IS(assign)) {
    std::string value = TRY(process(root->inside, assembly));

    CHECK(instructions::move(variable_register_bindings[x->name], value,
                             assembly));
    CHECK(instructions::clear_stack(assembly));
    stack = {};
    CHECK(process(root->outside, assembly));

  } else if (IS(add_assign)) {
    std::string value = TRY(process(root->inside, assembly));
    value = TRY(instructions::add(variable_register_bindings[x->name], value,
                                  assembly));
    CHECK(instructions::move(variable_register_bindings[x->name], value,
                             assembly));

    CHECK(instructions::clear_stack(assembly));
    stack = {};

    CHECK(process(root->outside, assembly));
  } else if (IS(sub_assign)) {
    std::string value = TRY(process(root->inside, assembly));

    value = TRY(instructions::subtract(variable_register_bindings[x->name],
                                       value, assembly));
    CHECK(instructions::move(variable_register_bindings[x->name], value,
                             assembly));
    CHECK(instructions::clear_stack(assembly));
    stack = {};
    CHECK(process(root->outside, assembly));
  } else if (IS(mul_assign)) {
    std::string value = TRY(process(root->inside, assembly));

    value = TRY(instructions::multiply(variable_register_bindings[x->name],
                                       value, assembly));
    CHECK(instructions::move(variable_register_bindings[x->name], value,
                             assembly));
    CHECK(instructions::clear_stack(assembly));
    stack = {};
    CHECK(process(root->outside, assembly));
  } else if (IS(div_assign)) {
    std::string value = TRY(process(root->inside, assembly));

    value = TRY(instructions::divide(variable_register_bindings[x->name], value,
                                     assembly));
    CHECK(instructions::move(variable_register_bindings[x->name], value,
                             assembly));
    CHECK(instructions::clear_stack(assembly));
    stack = {};
    CHECK(process(root->outside, assembly));
  } else if (IS(mod_assign)) {
    std::string value = TRY(process(root->inside, assembly));

    CHECK(instructions::mod(variable_register_bindings[x->name], value,
                            assembly));
    CHECK(instructions::clear_stack(assembly));
    stack = {};
    CHECK(process(root->outside, assembly));
  } else if (IS(if_definition)) {
    handler_type saved_current_handler_type = current_handler_type;
    current_handler_type = handler_type::IF;
    CHECK(process(root->inside, assembly)); // does the handler
    current_handler_type = saved_current_handler_type;
    CHECK(process(root->outside, assembly)); // does the other stuff

  } else if (IS(while_definition)) {
    handler_type saved_current_handler_type = current_handler_type;
    current_handler_type = handler_type::WHILE;
    CHECK(process(root->inside, assembly)); // does the handler
    current_handler_type = saved_current_handler_type;
    CHECK(process(root->outside, assembly)); // does the other stuff

  } else if ((std::holds_alternative<ast::handler>(root->info)) &&
             current_handler_type == handler_type::WHILE) {
    std::string skip_point = unique_point();
    std::string evaluate_point = unique_point();

    std::string saved_break_point = break_point;
    break_point = skip_point;
    std::string saved_continue_point = continue_point;
    continue_point = evaluate_point;

    CHECK(instructions::create_point(evaluate_point, assembly));
    std::string condition =
        TRY(process(root->inside, assembly)); // bool evaluation

    CHECK(instructions::jump_equals(skip_point, condition, "0",
                                    assembly)); // if its false, go skip it
    CHECK(instructions::clear_stack(assembly));
    stack = {};
    CHECK(process(root->outside, assembly)); // conditional jump into this

    CHECK(instructions::unconditional_jump(evaluate_point, assembly));
    CHECK(instructions::create_point(skip_point, assembly));

    break_point = saved_break_point;
    continue_point = saved_continue_point;

    // TODO: add break and continue

  } else if ((std::holds_alternative<ast::handler>(root->info)) &&
             current_handler_type == handler_type::IF &&
             std::holds_alternative<ast::else_definition>(
                 root->outside->info)) {
    std::string else_point = unique_point();
    std::string skip_point = unique_point();

    std::string condition =
        TRY(process(root->inside, assembly)); // bool evaluation

    CHECK(instructions::jump_equals(else_point, condition, "0",
                                    assembly)); // if its false, go skip it

    CHECK(instructions::clear_stack(assembly));
    stack = {};
    CHECK(process(root->outside, assembly)); // conditional jump into this
    CHECK(instructions::unconditional_jump(skip_point, assembly));

    CHECK(instructions::create_point(else_point, assembly));
    CHECK(process(root->inside->inside, assembly));
    CHECK(instructions::create_point(skip_point, assembly));
    CHECK(process(root->inside->outside, assembly));

  } else if ((std::holds_alternative<ast::handler>(root->info)) &&
             current_handler_type == handler_type::IF) {
    std::string skip_point = unique_point();

    std::string condition =
        TRY(process(root->inside, assembly)); // bool evaluation

    CHECK(instructions::jump_equals(skip_point, condition, "0",
                                    assembly)); // if its false, go skip it

    CHECK(instructions::clear_stack(assembly));
    stack = {};
    CHECK(process(root->outside, assembly)); // conditional jump into this

    CHECK(instructions::create_point(skip_point, assembly));

  } else if (IS(break_keyword)) {
    CHECK(instructions::unconditional_jump(break_point, assembly));
    CHECK(process(root->outside, assembly));

  } else if (IS(continue_keyword)) {
    CHECK(instructions::unconditional_jump(continue_point, assembly));
    CHECK(process(root->outside, assembly));
  } else if (IS(variable)) {
    if (!variable_register_bindings.contains(x->name)) {
      if (constants.contains(x->name)) {
        return constants[x->name].value;
      }

      return std::unexpected("Variable " + x->name + " doesn't exist");
    }

    return variable_register_bindings[x->name];
  } else if (IS(literal_value)) {
    return x->value;

  } else if (IS(dot)) {
    return convert_dot_to_constant(root).value;

  } else if (IS(add)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::add(first, second, assembly));
  } else if (IS(sub)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::subtract(first, second, assembly));
  } else if (IS(mul)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::multiply(first, second, assembly));
  } else if (IS(div)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::divide(first, second, assembly));
  } else if (IS(mod)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::mod(first, second, assembly));
  } else if (IS(and_op)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::and_op(first, second, assembly));
  } else if (IS(or_op)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::or_op(first, second, assembly));
  } else if (IS(negative)) {
    std::string first = TRY(process(root->inside, assembly));

    return TRY(instructions::negative(first, assembly));
  } else if (IS(not_op)) {
    std::string first = TRY(process(root->inside, assembly));

    return TRY(instructions::not_op(first, assembly));
  } else if (IS(gt)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::greater_than(first, second, assembly));
  } else if (IS(lt)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::less_than(first, second, assembly));
  } else if (IS(eq)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::equal(first, second, assembly));
  } else if (IS(ne)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::not_equal(first, second, assembly));
  } else if (IS(ge)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::greater_equal(first, second, assembly));
  } else if (IS(le)) {
    std::string first = TRY(process(root->inside, assembly));
    std::string second = TRY(process(root->outside, assembly));

    return TRY(instructions::less_equal(first, second, assembly));
  } else if (IS(else_definition)) { // if keyword handles the else keyword
  } else if (IS(drop)) {
    for (int i = 0; i < x->names.size(); i++) {
      std::string &name = x->names[i];

      if (name == "*") {
        register_types = {
            {"eax", type::UNDEFINED},  {"ebx", type::UNDEFINED},
            {"ecx", type::UNDEFINED},  {"edx", type::UNDEFINED},
            {"edi", type::UNDEFINED},  {"esi", type::UNDEFINED},
            {"xmm0", type::UNDEFINED}, {"xmm1", type::UNDEFINED},
            {"xmm2", type::UNDEFINED}, {"xmm3", type::UNDEFINED},
            {"xmm4", type::UNDEFINED}, {"xmm5", type::UNDEFINED},
            {"xmm6", type::UNDEFINED}, {"xmm7", type::UNDEFINED},
        };

        variable_register_bindings = {};
        CHECK(process(root->outside, assembly));
        return {};
      }

      if (variable_register_bindings.contains(name)) {
        std::string reg_name = variable_register_bindings[name];
        register_types[reg_name] = type::UNDEFINED;

        variable_register_bindings.erase(name);
        CHECK(process(root->outside, assembly));
        return {};
      }
    }
  } else if (IS(to_cast)) {
    if (!variable_register_bindings.contains(x->name)) {
      return std::unexpected("Unknown variable " + x->name);
    }

    if (x->new_type == "f") {
      CHECK(instructions::cast_to_float(variable_register_bindings[x->name],
                                        assembly));
      if (current_handler_type == handler_type::NONE)
        register_types[variable_register_bindings[x->name]] = type::FLOAT;
      else
        register_types[variable_register_bindings[x->name]] = type::DYNAMIC;
    } else {
      CHECK(instructions::cast_to_int(variable_register_bindings[x->name],
                                      assembly));
      if (current_handler_type == handler_type::NONE)
        register_types[variable_register_bindings[x->name]] = type::INT;
      else
        register_types[variable_register_bindings[x->name]] = type::DYNAMIC;
    }
    CHECK(process(root->outside, assembly));
  } else if (IS(as_cast)) {
    if (!variable_register_bindings.contains(x->name)) {
      return std::unexpected("Unknown variable " + x->name);
    }

    if (x->new_type == "f") {
      if (current_handler_type == handler_type::NONE)
        register_types[variable_register_bindings[x->name]] = type::FLOAT;
      else
        register_types[variable_register_bindings[x->name]] = type::DYNAMIC;
    } else {
      if (current_handler_type == handler_type::NONE)
        register_types[variable_register_bindings[x->name]] = type::INT;
      else
        register_types[variable_register_bindings[x->name]] = type::DYNAMIC;
    }
    CHECK(process(root->outside, assembly));
  } else if (IS(mem_extract)) {
    if (!variable_register_bindings.contains(x->thing)) {
      return std::unexpected("Unknown variable " + x->thing);
    }

    std::string res = TRY(process(root->inside, assembly));
    CHECK(instructions::extract_from_memory_at_offset(
        variable_register_bindings[x->thing], res, assembly));
    CHECK(instructions::clear_stack(assembly));
    stack = {};

    CHECK(process(root->outside, assembly));
  } else if (IS(mem_inject)) {
    if (!variable_register_bindings.contains(x->thing)) {
      return std::unexpected("Unknown variable " + x->thing);
    }

    std::string res = TRY(process(root->inside, assembly));
    CHECK(instructions::inject_into_memory_at_offset(
        variable_register_bindings[x->thing], res, assembly));
    CHECK(instructions::clear_stack(assembly));
    stack = {};
    CHECK(process(root->outside, assembly));
  } else {
    return std::unexpected("Unsupported instruction");
  }

  return {};
}

std::expected<std::vector<std::string>, std::string> run(ast::node *root) {
  program_root = root;
  std::vector<std::string> assembly;

  assembly.push_back("section .data");
  assembly.push_back(
      "register_types: db 0, 0, 0, 0, 0, 0, 0, 0"); // one type space for each
                                                    // xmm
  assembly.push_back("section .text");
  assembly.push_back("jmp skip_crash");
  assembly.push_back("crash:");
  assembly.push_back("jmp $");
  assembly.push_back("skip_crash:");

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
