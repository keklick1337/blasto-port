#!/usr/bin/env python3
"""Write docs/LUA-API.md, the reference of the Lua interface.

  gen_lua_api.py            writes the document
  gen_lua_api.py --check    fails when it is out of date or when something is not described

What exists comes from the lists the program uses (commands.def, events.def, fields.def), what it means from
lua_api.json beside this file. A new command, event or field needs an entry there; an entry whose name is gone has to go.

In the texts of lua_api.json [[wait]] is a link to a command, [[event.hit]] to an event, [[Actor.health]] to a field.
A command there may have:
  text       what it does
  on         what stands before the colon: actor (if nothing is said), surface, level, object
  args       better names for the arguments; how many there are is checked
  optional   so many of the last arguments can be left out
  returns    name of the command's own result
  outs       names of the further results, if those of commands.def are not good
  also       other ways to call it, as whole calls
  uncertain  what is not known for sure; a field has 1 there
  effect     "none": does nothing in the port
"""

import argparse
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SCRIPT = "tools/scripts/gen_lua_api.py"

# Lua name of a structure of fields.def, as the texts use it. Those of a player are read with `game.` too.
STRUCTS = {"Actor": "Actor", "TaggedObject": "TaggedObject", "LevelInstance": "Level", "Group": "Group",
           "Model": "Model", "GameState": "Game", "PlayerState": "Game"}
TYPES = {"s32": "int", "u32": "int", "s16": "short", "u8": "byte", "EntityRef": "object", "Vec3i": "vector",
         "Vec3s": "vector of short", "Name8": "text", "SafePosition": "internal"}
STRING = r'"((?:[^"\\]|\\.)*)"'


class Problems(list):
    def add(self, text):
        self.append(text)


# --- The lists of the program -----------------------------------------------------------------------------------------


def read(root, path):
    with open(os.path.join(root, path), encoding="utf-8") as f:
        return f.read()


def entries(text, macro):
    """The lines macro(...) of a .def file; a line that looks like one and cannot be read is an error."""
    return [line for line in text.splitlines() if re.match(rf"{macro}\w*\(", line)]


def read_commands(root):
    commands = {}
    pattern = re.compile(rf"BL_COMMAND\((\w+), (\w+), (\w+), (\w+), (\w+), (\w+), {STRING}, {STRING}, {STRING}\)")
    for line in entries(read(root, "src/game/script/commands.def"), "BL_COMMAND"):
        m = pattern.match(line)
        if m is None:
            sys.exit(f"commands.def: cannot read: {line}")
        name, scope, flow, result, args = m[3], m[4], m[5], m[6], m[7]
        if scope == "Inline":
            continue  # part of the language: +, if, jumps
        # Of two with one name the first is what Lua gets.
        commands.setdefault(name, {"scope": scope, "waits": flow == "Wait", "result": result != "None",
                                   "args": [a.split(":") for a in args.split()]})
    return commands


def read_events(root):
    events = {}
    for line in entries(read(root, "src/game/script/events.def"), "BL_SCRIPT_EVENT"):
        m = re.match(r"BL_SCRIPT_EVENT\((\w+), (\w+),", line)
        if m is None:
            sys.exit(f"events.def: cannot read: {line}")
        events[m[2]] = m[1]
    return events


def read_fields(root):
    fields = {}
    for line in entries(read(root, "src/game/state/fields.def"), "BL_"):
        m = re.match(r"BL_(FIELD|ARRAY|FIELD_AS)\((\w+), (\w+), (\w+), (\w+), (.*)\)", line)
        if m is None:
            sys.exit(f"fields.def: cannot read: {line}")
        kind, struct, value, name, rest = m[1], m[2], m[4], m[5], m[6]
        if struct not in STRUCTS or value not in TYPES:
            sys.exit(f"{SCRIPT}: unknown structure or type: {line}")
        shown = TYPES[value]
        if kind == "FIELD_AS":
            name = re.match(STRING, rest)[1]
        elif kind == "ARRAY":
            shown = f"list of {re.match(r'[0-9]+', rest)[0]} {shown}" if shown != "internal" else shown
        fields.setdefault(struct, {})[name] = shown
    return fields


def read_methods(root):
    """What script_lua.cpp puts into `s` and among the globals by itself; None where the list is not found."""
    text = read(root, "src/game/script/script_lua.cpp")
    found = {}
    for name in ("kMethods", "kArithmetic", "kDeclarations"):
        m = re.search(rf"luaL_Reg {name}\[\] = \{{(.*?)\}};", text, re.DOTALL)
        found[name] = set(re.findall(r'\{"(\w+)"', m[1])) if m else None
    return found


# --- Signatures -------------------------------------------------------------------------------------------------------


def passed_arguments(command):
    """Names of the arguments a call has: results are not passed, a vector is three numbers."""
    names = []
    for name, kind in command["args"]:
        if kind in ("out", "vec_out"):
            continue
        if kind == "out...":
            continue
        if kind == "vec":
            names += [f"{name}_{axis}" for axis in "xyz"]
        else:
            names.append(name + ("..." if kind.endswith("...") else ""))
    return names


def result_names(command, entry, where, problems):
    names = []
    if command["result"]:
        names.append(entry.get("returns", "result"))
        if "returns" not in entry:
            problems.add(f"{where}: name its result in `returns`")
    elif "returns" in entry:
        problems.add(f"{where}: has no result, but `returns`")
    outs = []
    for name, kind in command["args"]:
        if kind in ("out", "inout"):
            outs.append(name)
        elif kind == "vec_out":
            outs += list("xyz")
        elif kind == "out...":
            outs.append("...")
    if "outs" in entry:
        better = entry["outs"].split()
        if len(better) != len(outs):
            problems.add(f"{where}: {len(outs)} further results, `outs` has {len(better)}")
        outs = better
    return names + outs


def signature(name, command, entry, problems):
    where = f"command {name}"
    arguments = passed_arguments(command)
    if "args" in entry:
        better = entry["args"].split()
        if len(better) != len(arguments):
            problems.add(f"{where}: {len(arguments)} arguments ({' '.join(arguments)}), `args` has {len(better)}")
        arguments = [new + ("..." if old.endswith("...") else "") for new, old in zip(better, arguments)]
    optional = entry.get("optional", 0)
    if optional > len(arguments):
        problems.add(f"{where}: `optional` is larger than the number of its arguments")
        optional = 0
    needed = len(arguments) - optional
    call = ", ".join(arguments[:needed])
    if optional:
        call += ("[, " if needed else "[") + ", ".join(arguments[needed:]) + "]"
    prefix = {"Script": "s:", "Game": "game."}.get(command["scope"])
    if prefix is None:
        on = entry.get("on", "actor")
        if on not in ("actor", "surface", "level", "object"):
            problems.add(f"{where}: `on` is {on}")
        prefix = on + ":"
    elif "on" in entry:
        problems.add(f"{where}: works on no object, but has `on`")
    results = result_names(command, entry, where, problems)
    return (", ".join(results) + " = " if results else "") + f"{prefix}{name}({call})"


# --- The document -----------------------------------------------------------------------------------------------------


def slug(title):
    """The anchor GitHub gives to a heading."""
    return re.sub(r"[^\w\- ]", "", title.lower()).replace(" ", "-")


class Document:
    def __init__(self, data, commands, events, fields, problems):
        self.data, self.commands, self.events, self.fields = data, commands, events, fields
        self.problems = problems
        self.methods = {n for g in data["script"]["groups"] for e in g["entries"]
                        for n in re.findall(r"\bs:(\w+)", e["call"])}
        self.lines = []

    def links(self, text, where):
        def link(m):
            name = m[1]
            if name.startswith("event."):
                if name[6:] in self.events:
                    return f"[`{name}`](#event-{name[6:]})"
            elif "." in name:
                struct, field = name.split(".", 1)
                if any(STRUCTS[s] == struct and field in names for s, names in self.fields.items()):
                    return f"[`{field}`](#{struct.lower()}-{field})"
            elif name in self.commands:
                return f"[`{name}`](#{name})"
            self.problems.add(f"{where}: [[{name}]] does not exist")
            return name
        return re.sub(r"\[\[([\w.]+)\]\]", link, text)

    def put(self, *lines):
        self.lines += lines

    def paragraphs(self, texts, where):
        for text in [texts] if isinstance(texts, str) else texts:
            if text:
                self.put(self.links(text, where), "")

    def table(self, head, rows, where):
        self.put("| " + " | ".join(head) + " |", "|" + "---|" * len(head))
        for row in rows:
            if len(row) != len(head):
                self.problems.add(f"{where}: a row of the table has {len(row)} cells, not {len(head)}")
            self.put("| " + " | ".join(self.links(cell, where).replace("\n", " ").replace("|", "\\|")
                                       for cell in row) + " |")
        self.put("")

    def example(self, lines, where):
        if not lines:
            return
        self.put("```lua", *lines, "```", "")
        # What an example uses has to exist too.
        code = re.sub(r'--.*|"[^"]*"', "", "\n".join(lines))
        objects = {n for names in self.fields.values() for n in names}
        vectors = {f"{n}_{axis}" for names in self.fields.values() for n, shown in names.items()
                   if shown.startswith("vector") for axis in "xyz"}
        for owner, sign, name in re.findall(r"\b(\w+)([.:])(\w+)", code):
            if owner in ("math", "string", "table", "part"):
                continue
            if owner == "event":
                known = name in self.events
            elif owner == "s":
                known = name in self.commands or name in self.methods or name in ("result", "subject", "owner")
            elif name in self.commands:
                # game.command() with a dot, everything else with a colon
                known = (self.commands[name]["scope"] == "Game") == (sign == ".")
            else:
                known = sign == "." and (name in vectors or name in objects or re.sub(r"_\d+$", "", name) in objects)
            if not known:
                self.problems.add(f"{where}: the example uses {owner}{sign}{name}, which does not exist")

    def calls(self, group, where):
        rows = [[f"`{e['call']}`", e["text"]] for e in group["entries"]]
        self.table(["Name", "What it does"], rows, where)

    # The chapters

    def write(self):
        d = self.data
        self.put("# Lua reference", "",
                 f"<!-- Written by {SCRIPT} from the lists of the program and tools/scripts/lua_api.json. Do not edit:"
                 " change the JSON file and run the script. -->", "")
        self.paragraphs(d["about"], "about")
        self.contents()
        self.reading()
        self.globals()
        self.running_script()
        self.command_topics()
        self.event_list()
        self.field_lists()
        self.button_list()
        self.index()
        return "\n".join(self.lines).rstrip("\n") + "\n"

    def contents(self):
        d = self.data
        self.put("## Contents", "")
        self.put("- [How to read this](#how-to-read-this)", "- [Globals](#globals) and [kinds of scripts](#kinds)",
                 "- [The running script `s`](#script)", "- [Commands](#commands)")
        self.put(*[f"  - [{t['title']}](#t-{t['id']})" for t in d["topics"]])
        self.put("- [Events](#events)", "- [Fields](#fields)")
        self.put(*[f"  - [{f['title']}](#{self.field_anchor(f)})" for f in d["fields"]])
        self.put("- [Buttons](#buttons)", "- [All commands by name](#all-commands-by-name)", "")

    def reading(self):
        r = self.data["reading"]
        self.put("## How to read this", "")
        self.paragraphs(r["text"], "reading")
        self.table(r["table"]["head"], r["table"]["rows"], "reading")
        self.paragraphs(r["after"], "reading")

    def globals(self):
        g = self.data["globals"]
        self.put("## Globals", "")
        self.paragraphs(g["text"], "globals")
        for group in g["groups"]:
            self.put(f"### {group['title']}", "")
            self.paragraphs(group.get("text", ""), "globals")
            self.calls(group, "globals")
        self.paragraphs(g["after"], "globals")
        self.put('<a id="kinds"></a>', "", "### Kinds of scripts", "")
        self.table(self.data["kinds"]["head"], self.data["kinds"]["rows"], "kinds")

    def running_script(self):
        s = self.data["script"]
        self.put('<a id="script"></a>', "", "## The running script `s`", "")
        self.paragraphs(s["text"], "script")
        self.example(s["example"], "script")
        for group in s["groups"]:
            self.put(f"### {group['title']}", "")
            self.paragraphs(group.get("text", ""), "script")
            self.example(group.get("example"), "script")
            self.calls(group, "script")
        self.paragraphs(s["after"], "script")

    def command_topics(self):
        self.put("## Commands", "")
        for topic in self.data["topics"]:
            where = f"topic {topic['id']}"
            self.put(f'<a id="t-{topic["id"]}"></a>', "", f"### {topic['title']}", "")
            self.paragraphs(topic["text"], where)
            self.example(topic.get("example"), where)
            rows = []
            for name, entry in topic["commands"].items():
                command = self.commands.get(name)
                if command is None:
                    continue  # reported by check_names
                text = self.links(entry["text"], f"command {name}")
                if entry.get("effect") == "none":
                    text = "*No effect.* " + text
                if "uncertain" in entry:
                    text += f" *Not certain:* {entry['uncertain']}"
                calls = [signature(name, command, entry, self.problems)] + entry.get("also", [])
                for call in calls[1:]:
                    if not re.search(rf"[:.]{name}\(", call):
                        self.problems.add(f"command {name}: `also` has another command")
                rows.append([f'<a id="{name}"></a>' + "<br>".join(f"`{call}`" for call in calls)
                             + (" *waits*" if command["waits"] else ""), text])
            self.table(["Command", "What it does"], rows, where)
            for table in topic.get("tables", []):
                self.put(f"**{table['title']}**", "")
                self.table(table["head"], table["rows"], where)
            self.paragraphs(topic.get("note", ""), where)

    def event_list(self):
        self.put("## Events", "")
        self.paragraphs(self.data["events_text"], "events")
        for group in self.data["events"]:
            where = f"events, {group['title']}"
            self.put(f"### {group['title']}", "")
            self.paragraphs(group["text"], where)
            rows = [[f'<a id="event-{name}"></a>`event.{name}`', self.events[name], e["text"], e.get("arg", "")]
                    for name, e in group["events"].items() if name in self.events]
            self.table(["Event", "Number", "When", "Argument"], rows, where)

    @staticmethod
    def field_anchor(owner):
        return "f-" + (owner.get("id") or ("every" if owner["struct"] == "*" else STRUCTS[owner["struct"]].lower()))

    def field_lists(self):
        self.put("## Fields", "")
        self.paragraphs(self.data["fields_text"], "fields")
        seen = set()
        for owner in self.data["fields"]:
            struct = owner["struct"]
            shown = "Actor" if struct == "*" else STRUCTS[struct]
            types = self.fields["Actor" if struct == "*" else struct]
            self.put(f'<a id="{self.field_anchor(owner)}"></a>', "", f"### {owner['title']}", "")
            self.paragraphs(owner["text"], f"fields of {shown}")
            for group in owner["groups"]:
                where = f"fields of {shown}, {group['title']}"
                if group["title"]:
                    self.put(f"#### {group['title']}", "")
                self.paragraphs(group.get("text", ""), where)
                rows = []
                for name, entry in group["fields"].items():
                    if name not in types:
                        continue  # reported by check_names
                    entry = {"text": entry} if isinstance(entry, str) else entry
                    text = entry["text"] + (" *Not certain.*" if entry.get("uncertain") else "")
                    access = entry.get("access", group.get("access", "yes"))
                    if access not in ("yes", "no"):
                        self.problems.add(f"{where}: access of {name} is {access}")
                    if types[name] == "text" and access != "no":
                        self.problems.add(f"{where}: {name} is a text and cannot be written")
                    anchor = f"{shown.lower()}-{name}"
                    mark = "" if anchor in seen else f'<a id="{anchor}"></a>'
                    seen.add(anchor)
                    rows.append([f"{mark}`{name}`", types[name], access, text])
                self.table(["Field", "Type", "Write", "Meaning"], rows, where)

    def button_list(self):
        b = self.data["buttons"]
        self.put("## Buttons", "")
        self.paragraphs(b["text"], "buttons")
        self.table(b["head"], b["rows"], "buttons")

    def index(self):
        self.put("## All commands by name", "")
        letters = {}
        for name in sorted(self.commands):
            letters.setdefault(name[0].upper(), []).append(f"[{name}](#{name})")
        for letter, names in letters.items():
            self.put(f"**{letter}** " + " · ".join(names), "")


# --- Checks -----------------------------------------------------------------------------------------------------------


def check_names(data, commands, events, fields, methods, problems):
    def compare(what, described, existing):
        for name in sorted({n for n in described if described.count(n) > 1}):
            problems.add(f"{what} {name} is described twice")
        for name in sorted(set(existing) - set(described)):
            problems.add(f"{what} {name} has no description in lua_api.json")
        for name in sorted(set(described) - set(existing)):
            problems.add(f"{what} {name} is described and does not exist")

    compare("command", [n for t in data["topics"] for n in t["commands"]], commands)
    compare("event", [n for g in data["events"] for n in g["events"]], events)

    described = {}
    for owner in data["fields"]:
        names = [n for g in owner["groups"] for n in g["fields"]]
        for struct in owner["structs"] if owner["struct"] == "*" else [owner["struct"]]:
            # A model, for example, has no list of scripts.
            described.setdefault(struct, []).extend(
                n for n in names if owner["struct"] != "*" or n in fields[struct] or struct == "Actor")
    for struct, names in fields.items():
        compare(f"field {STRUCTS[struct]}", described.get(struct, []), names)

    def names_of(groups, pattern):
        return [n for g in groups for e in g["entries"] for n in re.findall(pattern, e["call"])]

    of_script = set(names_of(data["script"]["groups"], r"\bs:(\w+)"))
    of_globals = set(names_of(data["globals"]["groups"], r"^(\w+)\("))
    if methods["kMethods"] is not None:
        compare("method s:", sorted(of_script), methods["kMethods"])
    known = [methods["kArithmetic"], methods["kDeclarations"]]
    if None not in known:
        # `module` belongs to the lists of the disc's modules; names with _ are what the program writes itself.
        for name in sorted(n for n in known[0] | known[1] if n not in of_globals | {"module"} and n[0] != "_"):
            problems.add(f"global {name} has no description in lua_api.json")
        for name in sorted(of_globals - known[0] - known[1] - {"print"}):
            problems.add(f"global {name} is described and does not exist")


def check_links(text, directory, problems):
    anchors = re.findall(r'<a id="([^"]+)"></a>', text)
    for name in sorted({a for a in anchors if anchors.count(a) > 1}):
        problems.add(f"the anchor {name} is there twice")
    known = set(anchors)
    plain = re.sub(r"```.*?```", "", text, flags=re.DOTALL)
    known |= {slug(h) for h in re.findall(r"^#+ (.*)$", plain, re.MULTILINE)}
    for target in sorted(set(re.findall(r"\]\(([^)\s]+)\)", plain))):
        path, _, anchor = target.partition("#")
        if not path:
            if anchor not in known:
                problems.add(f"the link #{anchor} leads nowhere")
            continue
        file = os.path.join(directory, path)
        if not os.path.isfile(file):
            problems.add(f"the link {target} leads to no file")
        elif anchor:
            with open(file, encoding="utf-8") as f:
                other = f.read()
            if anchor not in {slug(h) for h in re.findall(r"^#+ (.*)$", other, re.MULTILINE)}:
                problems.add(f"the link {target} leads to no heading")
    for m in re.finditer(r"\[\[[^\]]*\]\]", plain):
        problems.add(f"{m[0]} was not understood")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="write nothing, fail when the document is not right")
    parser.add_argument("--root", default=ROOT, help="the repository")
    parser.add_argument("--data", help="another lua_api.json")
    parser.add_argument("--out", help="another place for the document")
    options = parser.parse_args()
    root = options.root
    with open(options.data or os.path.join(root, "tools/scripts/lua_api.json"), encoding="utf-8") as f:
        try:
            data = json.load(f)
        except ValueError as error:
            sys.exit(f"lua_api.json: {error}")
    commands, events, fields = read_commands(root), read_events(root), read_fields(root)
    if not commands or not events or not fields:
        sys.exit("the lists of the program are empty")

    problems = Problems()
    check_names(data, commands, events, fields, read_methods(root), problems)
    text = Document(data, commands, events, fields, problems).write()
    if f"{len(commands)} commands" not in text:
        problems.add(f"lua_api.json, about: there are {len(commands)} commands")
    out = options.out or os.path.join(root, "docs/LUA-API.md")
    check_links(text, os.path.join(root, "docs"), problems)
    if options.check:
        present = None
        if os.path.isfile(out):
            with open(out, encoding="utf-8") as f:
                present = f.read()
        if present != text:
            problems.add(f"{os.path.relpath(out, root)} is out of date: run python3 {SCRIPT}")
    for problem in problems:
        print(problem, file=sys.stderr)
    if problems:
        sys.exit(1)
    if not options.check:
        with open(out, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    print(f"{len(commands)} commands, {len(events)} events, {sum(len(f) for f in fields.values())} fields")


if __name__ == "__main__":
    main()
