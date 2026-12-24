#include "engine/config/config_console.h"

#include "engine/config/config.h"
#include "engine/console/registry.h"

namespace sh::config {

void register_config_commands(Config& config, console::Registry& registry) {
    using console::ArgType;
    const auto names = [&config](std::string_view, std::vector<console::Candidate>& out) {
        for (const Variable* v : config.variables()) out.push_back({v->name(), v->text()});
    };
    const auto name_arg = [&] {
        console::ArgSpec a;
        a.name = "setting";
        a.help = "name of a setting";
        a.complete = names;
        return a;
    };
    const auto show = [](console::Context& c, const Variable& v) {
        const std::string range = v.range_text();
        c.out.info(v.name() + " = " + v.text() + "  (default " + v.default_text() + (range.empty() ? "" : ", " + range) + ")");
        c.out.print(console::Level::Help, "  " + v.help());
    };

    console::CommandSpec set;
    set.name = "set";
    set.help = "shows or changes a setting";
    set.group = "settings";
    set.args = {name_arg()};
    console::ArgSpec value;
    value.name = "value";
    value.type = ArgType::Rest;
    value.optional = true;
    set.args.push_back(value);
    set.run = [&config, show](console::Context& c, const console::Args& a) {
        Variable* v = config.find(a.str(0));
        if (!v) return Result<void>::fail("no setting '" + a.str(0) + "'");
        if (a.has(1))
            if (auto r = v->parse(a.str(1)); !r) return r;
        show(c, *v);
        return Result<void>::ok();
    };
    (void)registry.add(set);

    console::CommandSpec reset;
    reset.name = "reset";
    reset.help = "puts a setting back to its default";
    reset.group = "settings";
    reset.args = {name_arg()};
    reset.run = [&config, show](console::Context& c, const console::Args& a) {
        Variable* v = config.find(a.str(0));
        if (!v) return Result<void>::fail("no setting '" + a.str(0) + "'");
        v->reset();
        show(c, *v);
        return Result<void>::ok();
    };
    (void)registry.add(reset);

    console::CommandSpec list;
    list.name = "settings";
    list.help = "lists the settings whose name contains a word";
    list.group = "settings";
    console::ArgSpec filter;
    filter.name = "filter";
    filter.optional = true;
    list.args = {filter};
    list.run = [&config](console::Context& c, const console::Args& a) {
        for (const Variable* v : config.variables())
            if (v->name().find(a.str(0)) != std::string::npos)
                c.out.info(v->name() + " = " + v->text() + (v->text() == v->default_text() ? "" : "  (default " + v->default_text() + ")"));
        return Result<void>::ok();
    };
    (void)registry.add(list);

    console::CommandSpec save;
    save.name = "saveconfig";
    save.help = "writes the settings to config.cfg";
    save.group = "settings";
    save.run = [&config](console::Context& c, const console::Args&) {
        auto r = config.save();
        if (r) c.out.info("saved " + config.file().string());
        return r;
    };
    (void)registry.add(save);
}

}  // namespace sh::config
