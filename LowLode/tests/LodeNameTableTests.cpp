#include <gtest/gtest.h>

#include "LodeDiagnostics.h"
#include "LodeNameTable.h".h "
#include "LowUtilString.h"
#include "LowUtilContainers.h"

TEST(NameTable, Dedupe)
{
  {
    Lode::NameTable l_Table;
    const Lode::NameId l_Id = l_Table.insert("player");
    const Lode::NameId l_Id2 = l_Table.insert("player");

    EXPECT_TRUE(l_Id.is_valid());
    EXPECT_TRUE(l_Id2.is_valid());
    EXPECT_TRUE(l_Id.index == l_Id2.index);
  }
}

TEST(NameTable, NonASCII)
{
  {
    Lode::NameTable l_Table;
    const Lode::NameId l_Id = l_Table.insert("größe");

    EXPECT_TRUE(l_Id.is_valid());

    const Low::Util::StringView l_Sv = l_Table.get_string(l_Id);

    EXPECT_EQ(l_Sv.length(), 7);
  }
}

TEST(NameTable, StringViewValidity)
{
  {
    Lode::NameTable l_Table;
    const Lode::NameId l_Id = l_Table.insert("myMessage");

    const Low::Util::StringView l_Sv = l_Table.get_string(l_Id);

    for (u32 i = 1; i < 3000; ++i) {
      l_Table.insert(Low::Util::String("Test") + LOW_TO_STRING(i));
    }

    EXPECT_EQ(l_Sv.length(), 9);
    EXPECT_EQ(l_Sv, "myMessage");
  }
}

