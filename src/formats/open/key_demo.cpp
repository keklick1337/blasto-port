#include "formats/open/key_demo.h"

#include "formats/open/json_fields.h"

namespace blasto::open {

std::string write_key_demo(const std::vector<std::uint16_t>& buttons) {
    sh::json::Writer json(true);
    json.begin_object().key("buttons").begin_array();
    for (std::size_t i = 0; i < buttons.size();) {
        std::size_t end = i;
        while (end < buttons.size() && buttons[end] == buttons[i]) ++end;
        json.inline_next().begin_array().value(buttons[i]).value(static_cast<std::int64_t>(end - i)).end_array();
        i = end;
    }
    json.end_array().end_object();
    return json.take();
}

sh::Result<std::vector<std::uint16_t>> read_key_demo(std::string_view text) {
    using Out = sh::Result<std::vector<std::uint16_t>>;
    const auto parsed = sh::json::parse(text);
    if (!parsed) return Out::fail(parsed.error());
    JsonErrors errors;
    const JsonFields root(parsed.value(), errors, {"buttons"});
    std::vector<std::uint16_t> out;
    const auto* list = root.need("buttons");
    if (list != nullptr && list->is_array()) {
        for (const sh::json::Value& run : list->array()) {
            if (!run.is_array() || run.array().size() != 2) {
                errors.add(run, "buttons must be a list of [buttons, ticks]");
                break;
            }
            const auto buttons = root.checked<std::uint16_t>(run.array()[0], "buttons");
            const auto ticks = root.checked<std::uint16_t>(run.array()[1], "buttons");
            out.insert(out.end(), ticks, buttons);
        }
    }
    return errors.ok() ? Out::ok(std::move(out)) : Out::fail(errors.message());
}

}  // namespace blasto::open
