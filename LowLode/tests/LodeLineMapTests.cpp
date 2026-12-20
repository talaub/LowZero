#include <gtest/gtest.h>

#include "LodeLineMap.h"

TEST(LineMap, Locate)
{
  struct Row
  {
    const char *code;
    u32 offset;
    u32 line;
    u32 col;
  };

  const Row l_Rows[] = {
      // one line
      {"abc", 0, 1, 1},
      {"abc", 2, 1, 3},
      {"abc", 3, 1, 4}, // one past the end, where an "unexpected end" points

      // the newline itself belongs to the line it ends
      {"ab\ncd", 1, 1, 2},
      {"ab\ncd", 2, 1, 3},
      {"ab\ncd", 3, 2, 1},
      {"ab\ncd", 4, 2, 2},
      {"ab\ncd", 5, 2, 3},

      // empty lines
      {"\n\nx", 0, 1, 1},
      {"\n\nx", 1, 2, 1},
      {"\n\nx", 2, 3, 1},

      // a file that ends in a newline has an empty last line
      {"a\n", 1, 1, 2},
      {"a\n", 2, 2, 1},

      // empty file
      {"", 0, 1, 1},

      // Windows line endings: the \r is one more character of its line
      {"a\r\nb", 1, 1, 2},
      {"a\r\nb", 2, 1, 3},
      {"a\r\nb", 3, 2, 1},

      // the unknown types of the checker tests
      {"func a() {}\nfunc b(x: nope) {}\n\nfunc c(): other {}", 22, 2, 11},
      {"func a() {}\nfunc b(x: nope) {}\n\nfunc c(): other {}", 32, 4, 1},
      {"func a() {}\nfunc b(x: nope) {}\n\nfunc c(): other {}", 42, 4, 11},
  };

  for (const Row &i_Row : l_Rows) {
    SCOPED_TRACE(i_Row.code);
    SCOPED_TRACE(i_Row.offset);

    const Lode::LineMap l_Map(i_Row.code);
    const Lode::LineCol l_Pos = l_Map.locate(i_Row.offset);

    EXPECT_EQ(l_Pos.line, i_Row.line);
    EXPECT_EQ(l_Pos.col, i_Row.col);
  }
}

TEST(LineMap, OneMapAnswersManyQueries)
{
  const Lode::LineMap l_Map("one\ntwo\nthree");

  // asked out of order, the way a compiler walks nodes
  EXPECT_EQ(l_Map.locate(9).line, 3u);
  EXPECT_EQ(l_Map.locate(0).line, 1u);
  EXPECT_EQ(l_Map.locate(5).line, 2u);
  EXPECT_EQ(l_Map.locate(9).col, 2u);
}
