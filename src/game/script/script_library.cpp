#include "game/script/script_library.h"

#include <algorithm>

namespace blasto {

int ScriptEntry::function_at(s32 address) const {
    const auto it = std::ranges::lower_bound(code, address, {}, &std::pair<s32, int>::first);
    if (it != code.end() && it->first == address) return it->second;
    return any_address ? function : 0;
}

int ScriptItem::entry_at(s32 pc) const {
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (pc >= entries[i].start && pc < entries[i].start + entries[i].size) return static_cast<int>(i);
    }
    return -1;
}

u32 ScriptItem::signature() const {
    u32 sum = 0x811C9DC5u;
    const auto add = [&sum](u32 value) { sum = (sum ^ value) * 0x01000193u; };
    for (const ScriptEntry& entry : entries) {
        for (const Name8& text : {entry.name, entry.kind})
            for (const char c : text.chars) add(static_cast<u8>(c));
        add(static_cast<u32>(entry.start));
        add(static_cast<u32>(entry.size));
    }
    return sum;
}

s32 ScriptLibrary::add_module(std::string name) {
    modules_.push_back({std::move(name), {}, 0, 0});
    return module_count();
}

s32 ScriptLibrary::add_item(s32 module, Name8 name) {
    items_.push_back({});
    items_.back().name = name;
    items_.back().module = module;
    this->module(module).items.push_back(item_count());
    return item_count();
}

void ScriptLibrary::finish_module(s32 number) {
    ScriptModule& module = this->module(number);
    module.common = find_item(number, "COMMON");
    for (s32 item : module.items) this->item(item).common = module.common;
    if (module.common != 0) this->item(module.common).loaded = 1;
}

ScriptLibrary::Location ScriptLibrary::find_script(Name8 name, Name8 kind) const {
    for (std::size_t m = modules_.size(); m-- > 0;) {
        if (modules_[m].unloaded != 0) continue;
        for (std::size_t i = modules_[m].items.size(); i-- > 0;) {
            const s32 number = modules_[m].items[i];
            const ScriptItem& candidate = item(number);
            if (candidate.loaded != 1) continue;
            for (std::size_t e = 0; e < candidate.entries.size(); ++e) {
                const ScriptEntry& entry = candidate.entries[e];
                if (entry.name == name && (kind.empty() || entry.kind == kind)) return {number, static_cast<s32>(e)};
            }
        }
    }
    return {};
}

void ScriptLibrary::provide_script(Name8 name, Name8 kind) {
    if (name.empty() || find_script(name, kind)) return;
    for (std::size_t m = modules_.size(); m-- > 0;) {
        if (modules_[m].unloaded != 0) continue;
        for (std::size_t i = modules_[m].items.size(); i-- > 0;) {
            ScriptItem& item = this->item(modules_[m].items[i]);
            const bool has = std::any_of(item.entries.begin(), item.entries.end(),
                                         [&](const ScriptEntry& e) { return e.name == name && e.kind == kind; });
            if (!has) continue;
            item.unload_when_unused = 1;
            item.loaded = 1;
            return;
        }
    }
}

s32 ScriptLibrary::find_module(std::string_view name) const {
    for (std::size_t m = modules_.size(); m-- > 0;) {
        if (modules_[m].unloaded == 0 && modules_[m].name == name) return static_cast<s32>(m + 1);
    }
    return 0;
}

s32 ScriptLibrary::find_item(s32 number, Name8 name) const {
    if (number == 0) return 0;
    const std::vector<s32>& items = module(number).items;
    for (std::size_t i = items.size(); i-- > 0;) {
        if (item(items[i]).name == name) return items[i];
    }
    return 0;
}

void ScriptLibrary::release(s32 number) {
    ScriptItem& item = this->item(number);
    if (--item.use_count == 0 && item.unload_when_unused != 0) item.loaded = 0;
}

void ScriptLibrary::deliver_requested() {
    for (ScriptItem& item : items_) {
        if (item.loaded == kItemRequested && std::find(held_.begin(), held_.end(), item.name) == held_.end())
            item.loaded = 1;
    }
}

void ScriptLibrary::sync(StateIo& io) {
    u32 count = static_cast<u32>(items_.size());
    io.sync(count);
    if (io.is_loading() && count != items_.size()) {  // stored with other modules
        io.fail();
        return;
    }
    for (ScriptItem& item : items_) {
        // Scripts and triggers name their code by its number in the item: with other scripts of mods it would be
        // another.
        const u32 code = item.signature();
        u32 stored = code;
        io.sync(stored);
        if (stored != code) return io.fail();
        io.sync(item.use_count);
        io.sync(item.loaded);
        io.sync(item.unload_when_unused);
    }
    for (ScriptModule& module : modules_) io.sync(module.unloaded);
}

}  // namespace blasto
