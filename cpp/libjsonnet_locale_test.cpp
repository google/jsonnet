#include <iostream>
#include <sstream>
#include <clocale>
#include <cstring>
#include <locale>
#include <string>
#include <cassert>
#include <libjsonnet++.h>
#include "gtest/gtest.h"

// Regression test for the follwing issue: https://github.com/google/jsonnet/issues/722

// Define a custom numpunct facet, so that we don't rely on any particular locale
// being available on the system where the test is built and run.
class Punctuator : public std::numpunct<char> {
protected:
    virtual char do_decimal_point() const override { return '!'; }
    virtual std::string do_grouping() const override { return "\1\2"; }
    virtual char do_thousands_sep() const override { return '\''; }
};

class TestWithModifiedGlobalLocale : public testing::Test {
    protected:
        TestWithModifiedGlobalLocale():
            glocale_(std::locale::classic(), new Punctuator()) {}

        void SetUp() override {
            this->previous_global_locale_ = std::locale::global(this->glocale_);
        }
        void TearDown() override {
            std::locale::global(this->previous_global_locale_);
        }
    private:
        std::locale glocale_;
        std::locale previous_global_locale_;
};

TEST_F(TestWithModifiedGlobalLocale, Test) {
    std::string templatedJSONString { "20000.5" };

    // Self-test to make sure the custom global locale is actually being applied.
    std::ostringstream ss;
    ss << 20000.5;
    EXPECT_EQ(ss.str(), "20'00'0!5");

    jsonnet::Jsonnet jsonnet {};
    ASSERT_TRUE(jsonnet.init());

    std::string expanded;
    ASSERT_TRUE(jsonnet.evaluateSnippet("", templatedJSONString, &expanded))
        << "Error parsing Jsonnet: " << jsonnet.lastError();
    std::string expected = "20000.5\n";
    EXPECT_EQ(expected, expanded);
}

// Regression test for number literals being read with strtod(), which takes the decimal separator
// from LC_NUMERIC. That part of the locale cannot be reached with a custom facet the way the test
// above does it, so try a few locale names and skip where none of them is installed.
class TestWithModifiedNumericCLocale : public testing::Test {
    protected:
        void SetUp() override {
            const char *current = std::setlocale(LC_NUMERIC, nullptr);
            this->previous_ = current == nullptr ? "C" : current;
            for (const char *name : {"de_DE.UTF-8", "de_DE", "de-DE", "German_Germany.1252",
                                     "fr_FR.UTF-8", "fr_FR", "fr-FR"}) {
                if (std::setlocale(LC_NUMERIC, name) != nullptr &&
                    std::strcmp(std::localeconv()->decimal_point, ".") != 0) {
                    return;
                }
            }
            std::setlocale(LC_NUMERIC, this->previous_.c_str());
            GTEST_SKIP() << "no locale with a non-'.' decimal separator is installed";
        }
        void TearDown() override {
            std::setlocale(LC_NUMERIC, this->previous_.c_str());
        }
    private:
        std::string previous_;
};

TEST_F(TestWithModifiedNumericCLocale, Test) {
    jsonnet::Jsonnet jsonnet {};
    ASSERT_TRUE(jsonnet.init());

    std::string expanded;
    ASSERT_TRUE(jsonnet.evaluateSnippet("", "[0.5, 1.5, 2.5e1]", &expanded))
        << "Error parsing Jsonnet: " << jsonnet.lastError();
    std::string expected = "[\n   0.5,\n   1.5,\n   25\n]\n";
    EXPECT_EQ(expected, expanded);
}
