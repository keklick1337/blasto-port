#include "game/script/script_form.h"

#include "game/script/commands.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <map>
#include <memory>
#include <set>
#include <utility>

namespace blasto {

namespace {

struct Token {
    enum class Kind { Name, Keyword, Number, String, Symbol, End };
    Kind kind = Kind::End;
    std::string_view text;
    int line = 1;
};

struct FormError {
    int line;
    std::string what;
};

[[noreturn]] void fail(int line, std::string what) { throw FormError{line, std::move(what)}; }

constexpr std::array<std::string_view, 22> kKeywords = {
    "and", "break", "do",  "else", "elseif", "end",    "false",  "for",  "function", "goto",  "if",
    "in",  "local", "nil", "not",  "or",     "repeat", "return", "then", "true",     "until", "while"};

bool is_letter(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_'; }
bool is_digit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

class Lexer {
public:
    explicit Lexer(std::string_view text) : text_(text) {}

    std::vector<Token> read() {
        std::vector<Token> out;
        if (text_.starts_with("#")) skip_line();
        for (;;) {
            skip_blanks();
            Token token = next();
            out.push_back(token);
            if (token.kind == Token::Kind::End) return out;
        }
    }

private:
    char at(std::size_t i) const { return i < text_.size() ? text_[i] : '\0'; }

    void skip_line() {
        while (pos_ < text_.size() && text_[pos_] != '\n') ++pos_;
    }

    // The number of `=` of a long bracket that begins here, -1 = none.
    int long_bracket(std::size_t i) const {
        if (at(i) != '[') return -1;
        int level = 0;
        while (at(++i) == '=') ++level;
        return at(i) == '[' ? level : -1;
    }
    void skip_long(int level) {
        const std::string end = "]" + std::string(static_cast<std::size_t>(level), '=') + "]";
        const std::size_t found = text_.find(end, pos_ + static_cast<std::size_t>(level) + 2);
        if (found == std::string_view::npos) fail(line_, "a long text or comment does not end");
        line_ += static_cast<int>(std::count(text_.begin() + static_cast<std::ptrdiff_t>(pos_),
                                             text_.begin() + static_cast<std::ptrdiff_t>(found), '\n'));
        pos_ = found + end.size();
    }

    void skip_blanks() {
        for (; pos_ < text_.size(); ++pos_) {
            const char c = text_[pos_];
            if (c == '\n') {
                ++line_;
            } else if (c == '-' && at(pos_ + 1) == '-') {
                pos_ += 2;
                if (const int level = long_bracket(pos_); level >= 0)
                    skip_long(level);
                else
                    skip_line();
                --pos_;
            } else if (c != ' ' && c != '\t' && c != '\r' && c != '\f' && c != '\v') {
                return;
            }
        }
    }

    Token next() {
        Token token{Token::Kind::End, {}, line_};
        const std::size_t begin = pos_;
        if (pos_ >= text_.size()) return token;
        const char c = text_[pos_];
        if (is_letter(c)) {
            while (is_letter(at(pos_)) || is_digit(at(pos_))) ++pos_;
            token.text = text_.substr(begin, pos_ - begin);
            token.kind =
                std::ranges::find(kKeywords, token.text) != kKeywords.end() ? Token::Kind::Keyword : Token::Kind::Name;
            return token;
        }
        if (is_digit(c) || (c == '.' && is_digit(at(pos_ + 1)))) {
            const bool hexadecimal = c == '0' && (at(pos_ + 1) == 'x' || at(pos_ + 1) == 'X');
            for (;; ++pos_) {
                const char d = at(pos_);
                const bool exponent = hexadecimal ? d == 'p' || d == 'P' : d == 'e' || d == 'E';
                if (exponent && (at(pos_ + 1) == '+' || at(pos_ + 1) == '-'))
                    ++pos_;
                else if (!is_letter(d) && !is_digit(d) && d != '.')
                    break;
            }
            token.kind = Token::Kind::Number;
        } else if (c == '"' || c == '\'') {
            for (++pos_; at(pos_) != c; ++pos_) {
                if (pos_ >= text_.size() || text_[pos_] == '\n') fail(line_, "a text does not end");
                if (text_[pos_] == '\\') {
                    ++pos_;
                    if (at(pos_) == '\n') ++line_;
                }
            }
            ++pos_;
            token.kind = Token::Kind::String;
        } else if (const int level = long_bracket(pos_); level >= 0) {
            skip_long(level);
            token.kind = Token::Kind::String;
        } else {
            constexpr std::string_view kLong[] = {"...", "<<", ">>", "//", "==", "~=", "<=", ">=", "::", ".."};
            std::size_t size = 1;
            for (std::string_view symbol : kLong) {
                if (text_.substr(pos_).starts_with(symbol)) {
                    size = symbol.size();
                    break;
                }
            }
            pos_ += size;
            token.kind = Token::Kind::Symbol;
        }
        token.text = text_.substr(begin, pos_ - begin);
        return token;
    }

    std::string_view text_;
    std::size_t pos_ = 0;
    int line_ = 1;
};

// Tokens [first, last).
struct Range {
    std::size_t first = 0, last = 0;
    bool empty() const { return first >= last; }
};

struct Statement;
using Block = std::vector<std::unique_ptr<Statement>>;

struct Statement {
    enum class Kind { Plain, Local, LocalFunction, Wait, If, While, Repeat, Do, For, Return, Break };
    enum class Wait { Behind, Again, Call };  // where it goes on: behind it, at it, behind it after a subroutine

    Kind kind = Kind::Plain;
    Range all;
    bool waits = false;                   // something in it can wait
    std::vector<Range> tests;             // the conditions of if, elseif, while, repeat
    std::vector<Block> blocks;            // else is one more than there are tests
    std::vector<std::string_view> names;  // that `local` declares
    Range places;                         // the variables in front of `=`; also of a wait
    Range value;                          // behind it, or the call that waits
    Wait wait = Wait::Behind;
    bool call_has_count = false;  // s:call(target, count)
    Statement* loop = nullptr;    // that a break leaves
    int label = 0;                // of a loop that became jumps
};

struct Function {
    std::string part;  // empty: the one given to script()
    std::size_t script = 0;
    Range all;           // from `function` to behind `end`
    Range parameters;    // from behind `function` or the name to behind `)`
    std::string_view s;  // what it calls the running script
    Block body;
    bool by_hand = false;  // looks at s.pc itself
};

class Parser {
public:
    explicit Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {
        for (const CommandInfo& info : command_infos()) {
            if (info.flow != CommandFlow::Wait) continue;
            (info.scope == CommandScope::Script ? waits_of_script_ : waits_of_object_).insert(info.name);
        }
    }

    std::vector<Token> tokens_;
    std::vector<Function> functions;
    std::vector<ScriptForm> scripts;

    void read_file() {
        while (!at_end()) {
            const std::size_t first = pos_;
            if (is("function") && peek(1).text == "part" && peek(2).text == "." && peek(3).kind == Token::Kind::Name) {
                pos_ += 3;
                if (scripts.empty()) fail(line(), "a part belongs behind the script it is of");
                Function f;
                f.part = std::string(take().text);
                for (const std::string& name : scripts.back().parts) {
                    if (name == f.part) fail(line(), "the script has two parts '" + name + "'");
                }
                scripts.back().parts.push_back(f.part);
                f.script = scripts.size() - 1;
                read_function(f, first);
                functions.push_back(std::move(f));
            } else if (peek().text == "script" && peek(1).text == "(") {
                read_script();
            } else {
                statement();
            }
        }
    }

    // Is this the name of a command that waits, but not of a statement that does?
    bool waits_out_of_place(std::size_t name, std::string_view script) const {
        if (waits_in_place_.contains(name)) return false;
        const auto& waits = tokens_[name - 2].text == script ? waits_of_script_ : waits_of_object_;
        return waits.contains(tokens_[name].text);
    }

private:
    const Token& peek(std::size_t ahead = 0) const { return tokens_[std::min(pos_ + ahead, tokens_.size() - 1)]; }
    bool at_end() const { return peek().kind == Token::Kind::End; }
    int line() const { return peek().line; }
    bool is(std::string_view text) const {
        return peek().text == text && (peek().kind == Token::Kind::Keyword || peek().kind == Token::Kind::Symbol);
    }
    Token take() {
        const Token token = peek();
        if (!at_end()) ++pos_;
        return token;
    }
    bool accept(std::string_view text) {
        if (!is(text)) return false;
        ++pos_;
        return true;
    }
    void expect(std::string_view text) {
        if (accept(text)) return;
        fail(line(),
             "'" + std::string(text) + "' expected near '" + (at_end() ? "<eof>" : std::string(peek().text)) + "'");
    }

    // script("NAME", "KIND", function(self, s) ... end)
    void read_script() {
        pos_ += 2;
        ScriptForm form;
        if (peek().kind == Token::Kind::String) form.name = std::string(peek().text.substr(1, peek().text.size() - 2));
        for (int depth = 0; !at_end() && !(depth == 0 && is("function"));) {
            if (is(")") && depth == 0) break;
            if (is("(")) ++depth;
            if (is(")")) --depth;
            ++pos_;
        }
        scripts.push_back(std::move(form));
        if (is("function")) {
            Function f;
            f.script = scripts.size() - 1;
            const std::size_t first = pos_++;
            read_function(f, first);
            functions.push_back(std::move(f));
        }
        while (!at_end() && !is(")")) ++pos_;
        expect(")");
        accept(";");
    }

    // From its parameters on.
    void read_function(Function& f, std::size_t first) {
        f.parameters.first = pos_;
        expect("(");
        int number = 0;
        while (!is(")") && !at_end()) {
            const Token name = take();
            if (name.kind == Token::Kind::Name && ++number == 2) f.s = name.text;
        }
        expect(")");
        f.parameters.last = pos_;
        script_ = f.s;
        if (script_.empty()) fail(tokens_[first].line, "write function(self, s)");
        by_hand_ = false;
        loop_ = nullptr;
        inside_ = true;
        f.body = block();
        inside_ = false;
        f.by_hand = by_hand_;
        expect("end");
        f.all = {first, pos_};
    }

    bool block_ends() const { return at_end() || is("end") || is("else") || is("elseif") || is("until"); }

    Block block() {
        Block out;
        while (!block_ends()) {
            if (accept(";")) continue;
            out.push_back(statement());
            if (out.back()->kind == Statement::Kind::Return) break;
        }
        return out;
    }

    static bool any_waits(const Block& block) {
        return std::ranges::any_of(block, [](const auto& statement) { return statement->waits; });
    }

    Range condition() {
        const std::size_t first = pos_;
        expression();
        return {first, pos_};
    }

    std::unique_ptr<Statement> statement() {
        auto out = std::make_unique<Statement>();
        out->all.first = pos_;
        const int begins = line();
        const auto loop_body = [&] {
            Statement* outer = std::exchange(loop_, out.get());
            out->blocks.push_back(block());
            loop_ = outer;
        };
        if (accept("if")) {
            out->kind = Statement::Kind::If;
            do {
                out->tests.push_back(condition());
                expect("then");
                out->blocks.push_back(block());
            } while (accept("elseif"));
            if (accept("else")) out->blocks.push_back(block());
            expect("end");
        } else if (accept("while")) {
            out->kind = Statement::Kind::While;
            out->tests.push_back(condition());
            expect("do");
            loop_body();
            expect("end");
        } else if (accept("repeat")) {
            out->kind = Statement::Kind::Repeat;
            loop_body();
            expect("until");
            out->tests.push_back(condition());
        } else if (accept("do")) {
            out->kind = Statement::Kind::Do;
            out->blocks.push_back(block());
            expect("end");
        } else if (accept("for")) {
            out->kind = Statement::Kind::For;
            while (!is("do") && !at_end()) {
                if (is("in") || is("=") || is(",")) {
                    ++pos_;
                    expression();
                } else {
                    ++pos_;
                }
            }
            expect("do");
            loop_body();
            expect("end");
            if (any_waits(out->blocks[0]))
                fail(begins,
                     "a `for` loop cannot wait, its counter would be lost: count in s[-1] or a field and use `while`");
        } else if (accept("return")) {
            out->kind = Statement::Kind::Return;
            out->value.first = pos_;
            if (!block_ends() && !is(";")) expression_list();
            out->value.last = pos_;
            accept(";");
        } else if (accept("break")) {
            out->kind = Statement::Kind::Break;
            out->loop = loop_;
        } else if (accept("goto")) {
            ++pos_;
        } else if (accept("::")) {
            ++pos_;
            expect("::");
        } else if (is("function")) {
            pos_ += 1;
            while (!is("(") && !at_end()) ++pos_;
            function_body();
        } else if (accept("local")) {
            read_local(*out);
        } else {
            read_expression_statement(*out);
        }
        out->all.last = pos_;
        for (const Block& inner : out->blocks) out->waits |= any_waits(inner);
        return out;
    }

    void read_local(Statement& out) {
        if (accept("function")) {
            out.kind = Statement::Kind::LocalFunction;
            out.names.push_back(take().text);
            function_body();
            return;
        }
        out.kind = Statement::Kind::Local;
        out.places.first = pos_;
        do {
            out.names.push_back(take().text);
            if (is("<")) {
                if (inside_) fail(line(), "a script's local variable cannot be <" + std::string(peek(1).text) + ">");
                pos_ += 3;
            }
        } while (accept(","));
        out.places.last = pos_;
        if (!accept("=")) return;
        out.value.first = pos_;
        expression_list();
        out.value.last = pos_;
        look_for_wait(out);
    }

    void read_expression_statement(Statement& out) {
        const std::size_t first = pos_;
        suffixed();
        if (is("=") || is(",")) {
            while (accept(",")) suffixed();
            out.places = {first, pos_};
            expect("=");
            out.value.first = pos_;
            expression_list();
            out.value.last = pos_;
        } else {
            const Token& last = tokens_[pos_ - 1];
            if (last.text != ")" && last.kind != Token::Kind::String && last.text != "}")
                fail(tokens_[first].line,
                     "syntax error near '" + (at_end() ? "<eof>" : std::string(peek().text)) + "'");
            out.value = {first, pos_};
        }
        look_for_wait(out);
    }

    // Is the value one call of a command that waits?
    void look_for_wait(Statement& out) {
        if (!inside_ || last_call_.last != out.value.last || last_call_.first != out.value.first || out.value.empty())
            return;
        const std::string_view name = tokens_[call_name_].text, before = tokens_[call_name_ - 1].text;
        const bool of_script = before == ":" && call_name_ == out.value.first + 2 &&
                               tokens_[out.value.first].text == script_ && !script_.empty();
        if (of_script && name == "call") {
            if (call_arguments_ > 2) return;  // the old form: return s:call(target, count, back)
            if (!out.places.empty()) fail(tokens_[out.all.first].line, "s:call gives nothing: read s.result behind it");
            out.wait = Statement::Wait::Call;
            out.call_has_count = call_arguments_ == 2;
        } else if (of_script && waits_of_script_.contains(name)) {
            out.wait = name == "wait" ? Statement::Wait::Behind : Statement::Wait::Again;
        } else if (!of_script && (before == ":" || before == ".") && waits_of_object_.contains(name)) {
            out.wait = Statement::Wait::Again;
        } else {
            return;
        }
        out.waits = true;
        waits_in_place_.insert(call_name_);
        if (out.kind == Statement::Kind::Plain) out.kind = Statement::Kind::Wait;
    }

    void function_body() {
        const bool inside = std::exchange(inside_, false);  // a function in a function is Lua's own
        Statement* loop = std::exchange(loop_, nullptr);
        expect("(");
        while (!is(")") && !at_end()) ++pos_;
        expect(")");
        block();
        expect("end");
        inside_ = inside;
        loop_ = loop;
    }

    // --- Expressions: only where they end

    void expression_list() {
        do expression();
        while (accept(","));
    }

    void expression() {
        for (;;) {
            while (is("not") || is("-") || is("#") || is("~")) ++pos_;
            simple();
            constexpr std::string_view kBinary[] = {"+",  "-",  "*",  "/",   "//", "%", "^", "..", "<",  "<=", ">",
                                                    ">=", "==", "~=", "and", "or", "&", "|", "~",  "<<", ">>"};
            if (std::ranges::none_of(kBinary, [&](std::string_view op) { return is(op); })) return;
            ++pos_;
        }
    }

    void simple() {
        const Token& token = peek();
        if (token.kind == Token::Kind::Number || token.kind == Token::Kind::String || is("nil") || is("true") ||
            is("false") || is("...")) {
            ++pos_;
        } else if (is("{")) {
            table();
        } else if (accept("function")) {
            function_body();
        } else {
            suffixed();
        }
    }

    void table() {
        expect("{");
        while (!is("}") && !at_end()) {
            if (accept("[")) {
                expression();
                expect("]");
                expect("=");
            } else if (peek().kind == Token::Kind::Name && peek(1).text == "=") {
                pos_ += 2;
            }
            expression();
            if (!accept(",") && !accept(";")) break;
        }
        expect("}");
    }

    // name, (expression), and what follows: .field [index] :method(...) (...)
    void suffixed() {
        const std::size_t first = pos_;
        if (accept("(")) {
            expression();
            expect(")");
        } else if (peek().kind == Token::Kind::Name) {
            ++pos_;
        } else {
            fail(line(), "unexpected symbol near '" + (at_end() ? "<eof>" : std::string(peek().text)) + "'");
        }
        for (;;) {
            if (is(".") || is(":")) {
                ++pos_;
                if (peek().kind != Token::Kind::Name)
                    fail(line(), "a name expected near '" + std::string(peek().text) + "'");
                // s.pc: the script keeps account of its places itself.
                if (inside_ && pos_ == first + 2 && peek().text == "pc" && tokens_[first].text == script_)
                    by_hand_ = true;
                ++pos_;
            } else if (accept("[")) {
                expression();
                expect("]");
            } else if (is("(") || is("{") || peek().kind == Token::Kind::String) {
                const std::size_t name = pos_ - 1;
                int arguments = 1;
                if (accept("(")) {
                    arguments = 0;
                    if (!is(")")) {
                        do {
                            expression();
                            ++arguments;
                        } while (accept(","));
                    }
                    expect(")");
                } else if (is("{")) {
                    table();
                } else {
                    ++pos_;
                }
                last_call_ = {first, pos_};
                call_name_ = name;
                call_arguments_ = arguments;
            } else {
                return;
            }
        }
    }

    std::set<std::string_view> waits_of_script_, waits_of_object_;
    std::set<std::size_t> waits_in_place_;  // the names of the commands of all statements that wait
    std::size_t pos_ = 0;
    // Of the function that is being read:
    std::string_view script_;
    bool inside_ = false, by_hand_ = false;
    Statement* loop_ = nullptr;
    // The call that ended last.
    Range last_call_;
    std::size_t call_name_ = 0;
    int call_arguments_ = 0;
};

}  // namespace

class FormWriter {
public:
    FormWriter(const Parser& parser, ScriptFile& out) : parser_(parser), tokens_(parser.tokens_), out_(out) {}

    void write() {
        out_.scripts_ = parser_.scripts;
        std::size_t done = 0;
        for (std::size_t i = 0; i < parser_.functions.size(); ++i) {
            const Function& f = parser_.functions[i];
            copy({done, f.all.first});
            write_function(f);
            done = f.all.last;
        }
        copy({done, tokens_.size() - 1});
        put("\n");
    }

private:
    void put(std::string_view text) {
        if (!text_().empty() && text_().back() != '\n') text_() += ' ';
        text_() += text;
        line_ += static_cast<int>(std::count(text.begin(), text.end(), '\n'));
    }
    std::string& text_() { return hold_ ? held_ : out_.text_; }

    void copy(Range range) {
        for (std::size_t i = range.first; i < range.last; ++i) {
            const Token& token = tokens_[i];
            go_to_line(token);
            if (const auto it = replaced_.find(i); it != replaced_.end())
                put(it->second);
            else
                put(token.text);
        }
    }
    void go_to_line(const Token& token) {
        while (line_ < token.line) {
            text_() += '\n';
            ++line_;
        }
    }

    std::string number(std::size_t index) const { return "\1" + std::to_string(index) + "\2"; }
    // One more place of the present script where code goes on.
    std::string point() {
        numbers_.push_back(points_++);
        return number(numbers_.back());
    }
    static std::string label(std::string_view kind, std::size_t number) {
        return "__" + std::string(kind) + std::to_string(number);
    }

    void write_function(const Function& f) {
        ScriptForm& form = out_.scripts_[f.script];
        const bool is_part = !f.part.empty();
        go_to_line(tokens_[f.all.first]);
        if (is_part)
            put("__part(\"" + f.part + "\", function");
        else
            put("function");
        copy(f.parameters);
        if (f.by_hand) {
            if (is_part)
                fail(tokens_[f.all.first].line,
                     "a part cannot use " + std::string(f.s) + ".pc: write waits as statements");
            copy({f.parameters.last, f.all.last});
            form.by_hand = true;
            return;
        }
        s_ = f.s;
        // A wait anywhere else would let the script run on.
        for (std::size_t i = f.parameters.last; i + 2 < f.all.last; ++i) {
            if (tokens_[i].text != ":" || tokens_[i + 2].text != "(") continue;
            const std::string_view name = tokens_[i + 1].text;
            if (parser_.waits_out_of_place(i + 1, f.s))
                fail(tokens_[i + 1].line,
                     std::string(name) + " waits: it has to be a statement of its own, or `result = ...:" +
                         std::string(name) + "(...)`, not part of a condition, an expression or an inner function");
        }
        numbers_.clear();
        const std::size_t before = points_;
        const std::string begins = point();
        std::vector<std::pair<std::string, std::string>> places;
        std::swap(places, places_);
        prepare(f.body);
        const bool waits = std::ranges::any_of(f.body, [](const auto& statement) { return statement->waits; });
        if (!waits) {
            for (const auto& statement : f.body) copy(statement->all);
        } else {
            // The head can only be written when the body is known.
            hold_ = true;
            held_.clear();
            locals_ = {"__w"};
            flat(f.body);
            hold_ = false;
            // With the numbers of the original a place behind a wait can be the beginning too: that comes first.
            std::string head;
            for (const std::string& name : locals_) head += (head.empty() ? "local " : ", ") + name;
            head += " local __pc = " + s_ + ".pc";
            for (std::size_t i = 0; i < places_.size(); ++i)
                head += (i == 0 ? " if __pc == " + begins + " then elseif __pc == " : " elseif __pc == ") +
                        places_[i].first + " then goto " + places_[i].second;
            // Its lines were counted while it was written.
            const int line = line_;
            put(head + " end");
            put(held_);
            line_ = line;
        }
        std::swap(places, places_);
        const Token& end = tokens_[f.all.last - 1];
        go_to_line(end);
        if (f.body.empty() || f.body.back()->kind != Statement::Kind::Return) put("return " + s_ + ":ret()");
        put("end");
        std::string list = ", {";
        for (std::size_t i = before; i < points_; ++i) list += (i == before ? "" : ", ") + number(i);
        put(list + "}" + (is_part ? ")" : ""));
        form.points += static_cast<int>(points_ - before);
    }

    // Loops that become jumps get their numbers, and what leaves them or the script is written anew.
    void prepare(const Block& block) {
        for (const auto& statement : block) {
            Statement& it = *statement;
            const bool loop = it.kind == Statement::Kind::While || it.kind == Statement::Kind::Repeat;
            if (loop && it.waits) it.label = ++labels_;
            if (it.kind == Statement::Kind::Break && it.loop != nullptr && it.loop->label != 0)
                replaced_[it.all.first] = "goto " + label("b", static_cast<std::size_t>(it.loop->label));
            if (it.kind == Statement::Kind::Return && it.value.empty())
                replaced_[it.all.first] = "return " + s_ + ":ret()";
            for (const Block& inner : it.blocks) prepare(inner);
        }
    }

    // All local variables of the jumping blocks become variables of the function.
    void declare(std::string_view name) {
        for (std::size_t i = 0; i + 1 < scopes_.size(); ++i) {
            if (scopes_[i].contains(name)) fail(line_, "there is a local variable '" + std::string(name) + "' already");
        }
        scopes_.back().insert(name);
        if (std::ranges::find(locals_, name) == locals_.end()) locals_.emplace_back(name);
        if (locals_.size() > 150) fail(line_, "too many local variables");
    }

    // Statements of a level that something can jump into: Lua allows that only in the outermost block, and only when no
    // local variable is declared on the way.
    void flat(const Block& block) {
        scopes_.emplace_back();
        for (const auto& statement : block) flat(*statement);
        scopes_.pop_back();
    }

    void flat(const Statement& it) {
        go_to_line(tokens_[it.all.first]);
        switch (it.kind) {
            case Statement::Kind::Local:
                for (std::string_view name : it.names) declare(name);
                if (it.waits) return write_wait(it);
                copy(it.places);
                put("=");
                if (it.value.empty())
                    put("nil");
                else
                    copy(it.value);
                put(";");
                return;
            case Statement::Kind::LocalFunction:
                declare(it.names[0]);
                copy({it.all.first + 1, it.all.last});
                return;
            case Statement::Kind::Return:
                put("do");
                copy(it.all);
                put("end");
                return;
            case Statement::Kind::Wait:
                return write_wait(it);
            default:
                break;
        }
        if (!it.waits) {
            copy(it.all);
            put(";");
            return;
        }
        const auto unless = [&](Range test, const std::string& target) {
            put("if not (");
            copy(test);
            put(") then goto " + target + " end");
        };
        const auto is_true = [&](Range test) {
            return test.last == test.first + 1 && tokens_[test.first].text == "true";
        };
        switch (it.kind) {
            case Statement::Kind::Do:
                flat(it.blocks[0]);
                break;
            case Statement::Kind::While: {
                const auto n = static_cast<std::size_t>(it.label);
                put("::" + label("c", n) + "::");
                if (!is_true(it.tests[0])) unless(it.tests[0], label("b", n));
                flat(it.blocks[0]);
                put("goto " + label("c", n) + " ::" + label("b", n) + "::");
                break;
            }
            case Statement::Kind::Repeat: {
                const auto n = static_cast<std::size_t>(it.label);
                put("::" + label("c", n) + "::");
                flat(it.blocks[0]);
                unless(it.tests[0], label("c", n));
                put("::" + label("b", n) + "::");
                break;
            }
            case Statement::Kind::If: {
                const auto end = static_cast<std::size_t>(++labels_);
                for (std::size_t i = 0; i < it.blocks.size(); ++i) {
                    const auto next = static_cast<std::size_t>(++labels_);
                    if (i < it.tests.size()) unless(it.tests[i], label("e", next));
                    flat(it.blocks[i]);
                    if (i + 1 < it.blocks.size()) put("goto " + label("x", end));
                    if (i < it.tests.size()) put("::" + label("e", next) + "::");
                }
                put("::" + label("x", end) + "::");
                break;
            }
            default:
                break;
        }
    }

    void write_wait(const Statement& it) {
        const std::string here = point();
        const std::string target = label("p", numbers_.back());
        places_.emplace_back(here, target);
        if (it.wait == Statement::Wait::Call) {
            put("do return");
            copy({it.value.first, it.value.last - 1});
            put((it.call_has_count ? ", " : ", 0, ") + here + ") end ::" + target + "::");
            return;
        }
        if (it.wait == Statement::Wait::Again) put("::" + target + "::");
        std::string test = "__w";
        if (it.places.empty()) {
            put("if");
            copy(it.value);
        } else {
            put("__w,");
            copy(it.places);
            put("=");
            copy(it.value);
            put("if __w");
        }
        put("then " + s_ + ".pc = " + here + " return end");
        if (it.wait == Statement::Wait::Behind) put("::" + target + "::");
    }

    const Parser& parser_;
    const std::vector<Token>& tokens_;
    ScriptFile& out_;
    int line_ = 1;
    bool hold_ = false;
    std::string held_;
    std::map<std::size_t, std::string> replaced_;
    std::size_t points_ = 0;
    int labels_ = 0;
    std::string s_;
    std::vector<std::size_t> numbers_;
    std::vector<std::pair<std::string, std::string>> places_;  // number and label
    std::vector<std::string> locals_;
    std::vector<std::set<std::string_view>> scopes_;
};

sh::Result<ScriptFile> ScriptFile::read(std::string_view text) {
    using R = sh::Result<ScriptFile>;
    try {
        Parser parser(Lexer(text).read());
        parser.read_file();
        ScriptFile file;
        FormWriter(parser, file).write();
        return R::ok(std::move(file));
    } catch (const FormError& error) {
        return R::fail(std::to_string(error.line) + ": " + error.what);
    }
}

std::string ScriptFile::text(std::span<const s32> numbers) const {
    std::string out;
    out.reserve(text_.size());
    for (std::size_t i = 0; i < text_.size(); ++i) {
        if (text_[i] != '\1') {
            out += text_[i];
            continue;
        }
        std::size_t index = 0;
        while (text_[++i] != '\2') index = index * 10 + static_cast<std::size_t>(text_[i] - '0');
        out += std::to_string(index < numbers.size() ? numbers[index] : 0);
    }
    return out;
}

}  // namespace blasto
