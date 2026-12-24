#include "framework/sh_test.h"

#include "app/options.h"

#include <string>
#include <vector>

namespace {

sh::Result<blasto::app::Options> parse(std::vector<std::string> args) {
    args.insert(args.begin(), "BlastoPC");
    std::vector<char*> argv;
    for (std::string& a : args) argv.push_back(a.data());
    return blasto::app::parse_options(static_cast<int>(argv.size()), argv.data());
}

}  // namespace

SH_TEST(command_line_options) {
    const auto o = parse({"--image=/a b/x.cue", "--level", "A01", "--set", "msaa=0", "--set=log=*=debug", "--exec", "tone 2"});
    SH_CHECK(static_cast<bool>(o));
    if (!o) return;
    SH_CHECK(o.value().launch.image == "/a b/x.cue" && o.value().launch.level == "A01" && o.value().commands.size() == 1);
    SH_CHECK(o.value().settings.size() == 2 && o.value().settings[1].second == "*=debug");
    SH_CHECK(!o.value().fixed_step);
    const auto shot = parse({"--screenshot", "x.png"});
    SH_CHECK(static_cast<bool>(shot) && shot.value().frames == 60 && shot.value().fixed_step);
    SH_CHECK(!parse({"--frames", "0"}) && !parse({"--bogus"}) && !parse({"--level"}) && !parse({"--help=1"}));
}
