#include "framework/sh_test.h"

#include "i18n/strings.h"

using sh::i18n::Strings;

SH_TEST(strings_fall_back_and_format) {
    Strings s;
    SH_CHECK(static_cast<bool>(Strings::merge(s.base(), R"({"a": "one", "b": "two {0} of {1}"})")));
    SH_CHECK(static_cast<bool>(Strings::merge(s.language(), R"({"a": "один"})")));
    SH_CHECK(s("a") == "один" && s("b") == "two {0} of {1}" && s("missing.key") == "missing.key");
    SH_CHECK(s.format("b", {"3", "7"}) == "two 3 of 7");
    SH_CHECK(!Strings::merge(s.base(), "[1]") && !Strings::merge(s.base(), R"({"a": 5})"));
}
