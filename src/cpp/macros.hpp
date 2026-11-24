#pragma once

#define ARRAY(TYPE, ...) std::to_array<TYPE>({__VA_ARGS__})

#define TRY(x)                                                                 \
  ({                                                                           \
    auto &&_y = (x);                                                           \
    if (!_y) {                                                                 \
      return std::unexpected(std::move(_y).error());                           \
    }                                                                          \
    std::move(*_y);                                                            \
  })

#define CHECK(x)                                                               \
  do {                                                                         \
    auto &&_y = (x);                                                           \
    if (!_y)                                                                   \
      return std::unexpected(std::move(_y).error());                           \
  } while (false)
