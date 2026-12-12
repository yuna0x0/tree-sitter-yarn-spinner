#include "tree_sitter/array.h"
#include "tree_sitter/parser.h"

#include <string.h>

enum TokenType {
    NEWLINE,
    LINE_BREAK,
    INDENT,
    DEDENT,
    BLANK_LINE_FOLLOWING_OPTION,
    BODY_START,
    BODY_END,
    SHORTCUT_ARROW,
    LINE_GROUP_ARROW,
    TEXT_START,
    TEXT,
    COMMAND_TEXT_START,
    COMMAND_TEXT,
    HEADER_VALUE,
    CHARACTER_NAME,
    TEXT_AFTER_NAME,
    MARKUP_START,
    KEYWORD_END,
    ERROR_SENTINEL,
};

// Where the last option content is, relative to the line being ended. This is
// lastSeenIndentTrackingContent in IndentAwareLexer.cs, without line numbers.
enum OptionContent {
    OPTION_NONE,
    OPTION_ABOVE,
    OPTION_EARLIER,
};

enum MarkupTag {
    TAG_INVALID,
    TAG_VALID,
    TAG_NOMARKUP_OPEN,
    TAG_NOMARKUP_CLOSE,
};

// The serialized state is 8 bytes followed by the indent stack.
#define MAX_INDENTS ((TREE_SITTER_SERIALIZATION_BUFFER_SIZE - 8) / sizeof(uint16_t))

typedef struct {
    Array(uint16_t) indents;
    uint16_t last_indent;
    // Number of indentation characters on the current line.
    uint16_t line_start;
    uint16_t pending_dedents;
    uint8_t option_content;
    bool in_body;
    bool line_has_arrow;
    bool line_is_blank;
    bool pending_blank;
    bool pending_indent;
    // Between [nomarkup] and [/nomarkup], where no other tag is markup.
    bool in_nomarkup;
} Scanner;

typedef struct {
    int32_t first;
    int32_t last;
} Range;

// IDENTIFIER_HEAD in YarnSpinnerLexer.g4, as in grammar.js.
static const Range ID_HEAD[] = {
    {'A', 'Z'},         {'_', '_'},         {'a', 'z'},         {0x00A8, 0x00A8},
    {0x00AA, 0x00AA},   {0x00AD, 0x00AD},   {0x00AF, 0x00AF},   {0x00B2, 0x00B5},
    {0x00B7, 0x00BA},   {0x00BC, 0x00BE},   {0x00C0, 0x00D6},   {0x00D8, 0x00F6},
    {0x00F8, 0x02FF},   {0x0370, 0x167F},   {0x1681, 0x180D},   {0x180F, 0x1DBF},
    {0x1E00, 0x1FFF},   {0x200B, 0x200D},   {0x202A, 0x202E},   {0x203F, 0x2040},
    {0x2054, 0x2054},   {0x2060, 0x20CF},   {0x2100, 0x218F},   {0x2460, 0x24FF},
    {0x2776, 0x2793},   {0x2C00, 0x2DFF},   {0x2E80, 0x2FFF},   {0x3004, 0x3007},
    {0x3021, 0x302F},   {0x3031, 0xD7FF},   {0xF900, 0xFD3D},   {0xFD40, 0xFDCF},
    {0xFDF0, 0xFE1F},   {0xFE30, 0xFE44},   {0xFE47, 0xFEFE},   {0xFF00, 0xFFFD},
};

// What IDENTIFIER_CHARACTER adds to IDENTIFIER_HEAD.
static const Range ID_TAIL[] = {
    {'0', '9'}, {0x0300, 0x036F}, {0x1DC0, 0x1DFF}, {0x20D0, 0x20FF}, {0xFE20, 0xFE2F},
};

static const char *const COMMAND_KEYWORDS[] = {
    "if",   "elseif", "else", "endif",   "set",  "declare", "jump",  "detour",
    "enum", "case",   "endenum", "once", "endonce", "return", "local",
};

static inline void advance(TSLexer *lexer) { lexer->advance(lexer, false); }

static inline bool is_blank(int32_t c) { return c == ' ' || c == '\t'; }

static inline bool is_newline(int32_t c) { return c == '\n' || c == '\r'; }

// char.IsWhiteSpace in .NET, which IsEndOfCommandKeyword tests with.
static bool is_space(int32_t c) {
    return (c >= '\t' && c <= '\r') || c == ' ' || c == 0x85 || c == 0xA0 || c == 0x1680 ||
           (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F ||
           c == 0x205F || c == 0x3000;
}

static bool in_ranges(int32_t c, const Range *ranges, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (c >= ranges[i].first && c <= ranges[i].last) {
            return true;
        }
    }
    return false;
}

static bool is_id_head(int32_t c) {
    if (c >= 0x10000) {
        return c <= 0xEFFFD && (c & 0xFFFF) <= 0xFFFD;
    }
    return in_ranges(c, ID_HEAD, sizeof(ID_HEAD) / sizeof(*ID_HEAD));
}

static bool is_id_tail(int32_t c) {
    return is_id_head(c) || in_ranges(c, ID_TAIL, sizeof(ID_TAIL) / sizeof(*ID_TAIL));
}

static bool is_command_keyword(const char *word) {
    for (size_t i = 0; i < sizeof(COMMAND_KEYWORDS) / sizeof(*COMMAND_KEYWORDS); i++) {
        if (strcmp(word, COMMAND_KEYWORDS[i]) == 0) {
            return true;
        }
    }
    return false;
}

// HandleNewLineToken in IndentAwareLexer.cs. The tokens it inserts after the
// newline are queued here and returned by the following calls to the scanner.
static void track_indentation(Scanner *scanner, uint16_t indent, bool line_is_blank) {
    if (scanner->option_content != OPTION_NONE && line_is_blank) {
        scanner->pending_blank = scanner->option_content == OPTION_ABOVE;
        scanner->option_content = OPTION_NONE;
    }

    bool option_above = false;

    if (scanner->line_has_arrow) {
        if (indent > scanner->last_indent && scanner->indents.size < MAX_INDENTS) {
            array_push(&scanner->indents, indent);
            scanner->pending_indent = true;
        }
        scanner->line_has_arrow = false;
        option_above = true;
    }

    while (scanner->indents.size > 0 && indent < *array_back(&scanner->indents)) {
        (void)array_pop(&scanner->indents);
        scanner->pending_dedents++;
        if (scanner->indents.size == 0) {
            option_above = true;
        }
    }

    if (option_above) {
        scanner->option_content = OPTION_ABOVE;
    } else if (scanner->option_content == OPTION_ABOVE) {
        scanner->option_content = OPTION_EARLIER;
    }
    scanner->last_indent = indent;
}

// The token ends after the line terminator. The indentation of the next line is
// only looked at, so that it stays outside the nodes that end with this token.
static void scan_newline(Scanner *scanner, TSLexer *lexer) {
    if (lexer->lookahead == '\r') {
        advance(lexer);
    }
    if (lexer->lookahead == '\n') {
        advance(lexer);
    }
    lexer->mark_end(lexer);

    uint32_t indent = 0;
    uint32_t length = 0;
    for (; is_blank(lexer->lookahead); length++) {
        indent += lexer->lookahead == '\t' ? 8 : 1;
        advance(lexer);
    }

    bool line_is_blank = scanner->line_is_blank;
    scanner->in_nomarkup = false;
    scanner->line_is_blank = is_newline(lexer->lookahead);
    scanner->line_start = length < UINT16_MAX ? (uint16_t)length : UINT16_MAX;
    track_indentation(scanner, indent < UINT16_MAX ? (uint16_t)indent : UINT16_MAX, line_is_blank);
}

static void skip_blanks(TSLexer *lexer) {
    while (is_blank(lexer->lookahead)) {
        advance(lexer);
    }
}

static bool at_line_end(TSLexer *lexer) {
    return lexer->eof(lexer) || is_newline(lexer->lookahead);
}

// The name of a marker or of a property. It is lexed as an identifier, so it
// has to be one. LineParser.cs does not let a name start with an underscore.
static bool scan_markup_name(TSLexer *lexer, bool *is_nomarkup) {
    static const char NOMARKUP[] = "nomarkup";
    size_t length = 0;
    bool matches = true;

    if (lexer->lookahead == '_' || !is_id_head(lexer->lookahead)) {
        return false;
    }
    while (is_id_tail(lexer->lookahead)) {
        if (length >= sizeof(NOMARKUP) - 1 || lexer->lookahead != NOMARKUP[length]) {
            matches = false;
        }
        length++;
        advance(lexer);
    }
    *is_nomarkup = matches && length == sizeof(NOMARKUP) - 1;
    return true;
}

// A string value. The characters that end TEXT in TextMode end it in a string
// too, so a string that has one is not part of a marker.
static bool scan_markup_string(TSLexer *lexer) {
    advance(lexer);
    for (;;) {
        int32_t c = lexer->lookahead;
        if (at_line_end(lexer) || c == '\\' || c == '#' || c == '{') {
            return false;
        }
        advance(lexer);
        if (c == '"') {
            return true;
        }
        if ((c == '<' || c == '/') && lexer->lookahead == c) {
            return false;
        }
    }
}

// An expression as a value, up to its closing brace. The parser checks it.
static bool scan_markup_expression(TSLexer *lexer) {
    advance(lexer);
    for (;;) {
        int32_t c = lexer->lookahead;
        if (at_line_end(lexer) || c == '{') {
            return false;
        }
        advance(lexer);
        if (c == '}') {
            return true;
        }
        if (c == '/' && lexer->lookahead == '/') {
            return false;
        }
        if (c != '"') {
            continue;
        }
        for (;;) {
            c = lexer->lookahead;
            if (at_line_end(lexer)) {
                return false;
            }
            advance(lexer);
            if (c == '"') {
                break;
            }
            if (c == '\\') {
                if (at_line_end(lexer)) {
                    return false;
                }
                advance(lexer);
            }
        }
    }
}

static bool scan_markup_value(TSLexer *lexer) {
    int32_t c = lexer->lookahead;

    if (c == '"') {
        return scan_markup_string(lexer);
    }
    if (c == '{') {
        return scan_markup_expression(lexer);
    }
    if (c != '-' && !(c >= '0' && c <= '9')) {
        // A value without quotes has no underscore, unlike a name.
        if (c == '_' || !is_id_head(c)) {
            return false;
        }
        while (lexer->lookahead != '_' && is_id_tail(lexer->lookahead)) {
            advance(lexer);
        }
        return true;
    }

    if (c == '-') {
        advance(lexer);
    }
    for (int part = 0; part < 2; part++) {
        if (!(lexer->lookahead >= '0' && lexer->lookahead <= '9')) {
            return false;
        }
        while (lexer->lookahead >= '0' && lexer->lookahead <= '9') {
            advance(lexer);
        }
        if (lexer->lookahead != '.') {
            break;
        }
        if (part == 0) {
            advance(lexer);
        }
    }
    return true;
}

// Whether a marker follows a "[", by the rules of the markup parser in
// LineParser.cs: [name], [name=value], [name key=value], [name /], [/name]
// and [/]. The grammar parses the same text again, so this accepts nothing
// that the grammar rejects. A "[" that fails here is text.
static enum MarkupTag scan_markup_tag(TSLexer *lexer) {
    bool is_nomarkup = false;
    bool is_property;

    skip_blanks(lexer);
    if (lexer->lookahead == '/') {
        advance(lexer);
        skip_blanks(lexer);
        if (lexer->lookahead == ']') {
            return TAG_VALID;
        }
        if (!scan_markup_name(lexer, &is_nomarkup)) {
            return TAG_INVALID;
        }
        skip_blanks(lexer);
        if (lexer->lookahead != ']') {
            return TAG_INVALID;
        }
        return is_nomarkup ? TAG_NOMARKUP_CLOSE : TAG_VALID;
    }

    if (!scan_markup_name(lexer, &is_nomarkup)) {
        return TAG_INVALID;
    }
    skip_blanks(lexer);
    if (lexer->lookahead == ']') {
        return is_nomarkup ? TAG_NOMARKUP_OPEN : TAG_VALID;
    }
    if (lexer->lookahead == '=') {
        advance(lexer);
        skip_blanks(lexer);
        if (!scan_markup_value(lexer)) {
            return TAG_INVALID;
        }
        skip_blanks(lexer);
    }

    for (;;) {
        if (lexer->lookahead == ']') {
            return TAG_VALID;
        }
        if (lexer->lookahead == '/') {
            advance(lexer);
            skip_blanks(lexer);
            return lexer->lookahead == ']' ? TAG_VALID : TAG_INVALID;
        }
        if (!scan_markup_name(lexer, &is_property)) {
            return TAG_INVALID;
        }
        skip_blanks(lexer);
        if (lexer->lookahead != '=') {
            return TAG_INVALID;
        }
        advance(lexer);
        skip_blanks(lexer);
        if (!scan_markup_value(lexer)) {
            return TAG_INVALID;
        }
        skip_blanks(lexer);
    }
}

// TEXT in TextMode, returned as `type`. Whitespace at the end is left out,
// unless an expression, an escape or a "[" follows it. `found` is whether the
// token already has content, and `space` whether whitespace has been consumed
// since that content.
//
// Two things are not in the ANTLR grammar and come from LineParser.cs. A "["
// at the start of the token is the start of a marker, or text of its own when
// no marker follows. At the start of a line, text that ends at the first ":"
// is the name of a character.
static bool scan_line_text(Scanner *scanner, TSLexer *lexer, const bool *valid_symbols,
                           enum TokenType type, bool found, bool space) {
    bool allow_name = type == TEXT_START && valid_symbols[CHARACTER_NAME];
    lexer->result_symbol = (TSSymbol)type;

    if (!found && !space && lexer->lookahead == '[') {
        advance(lexer);
        lexer->mark_end(lexer);
        enum MarkupTag tag = valid_symbols[MARKUP_START] ? scan_markup_tag(lexer) : TAG_INVALID;
        if (scanner->in_nomarkup ? tag == TAG_NOMARKUP_CLOSE : tag != TAG_INVALID) {
            scanner->in_nomarkup = tag == TAG_NOMARKUP_OPEN;
            lexer->result_symbol = MARKUP_START;
        }
        return true;
    }

    for (;;) {
        int32_t c = lexer->lookahead;
        if (at_line_end(lexer) || c == '#') {
            break;
        }
        if (c == '{' || c == '\\' || c == '[') {
            if (space) {
                lexer->mark_end(lexer);
                found = true;
            }
            break;
        }
        if (c == ':' && allow_name) {
            if (found) {
                lexer->result_symbol = CHARACTER_NAME;
                return true;
            }
            allow_name = false;
        }
        advance(lexer);
        if (is_blank(c)) {
            space = true;
            continue;
        }
        if ((c == '<' || c == '/') && lexer->lookahead == c) {
            break;
        }
        lexer->mark_end(lexer);
        found = true;
        space = false;
    }
    return found;
}

// COMMAND_TEXT in CommandTextMode, with the same handling of whitespace.
static bool scan_command_text(TSLexer *lexer, bool found, bool space) {
    for (;;) {
        int32_t c = lexer->lookahead;
        if (lexer->eof(lexer) || is_newline(c) || c == '>') {
            break;
        }
        if (c == '{') {
            if (space) {
                lexer->mark_end(lexer);
                found = true;
            }
            break;
        }
        advance(lexer);
        if (is_blank(c)) {
            space = true;
            continue;
        }
        lexer->mark_end(lexer);
        found = true;
        space = false;
    }
    return found;
}

// The first text of a command, in CommandMode. A keyword followed by whitespace
// or ">" is left to the lexer, as IsEndOfCommandKeyword does.
static bool scan_command_text_start(TSLexer *lexer) {
    char word[8];
    size_t length = 0;
    while (length < sizeof(word) - 1 && lexer->lookahead >= 'a' && lexer->lookahead <= 'z') {
        word[length++] = (char)lexer->lookahead;
        advance(lexer);
    }
    word[length] = '\0';

    if (is_command_keyword(word) && (lexer->lookahead == '>' || is_space(lexer->lookahead))) {
        return false;
    }

    bool found = length > 0;
    if (!found && lexer->lookahead == '>') {
        advance(lexer);
        if (lexer->lookahead == '>') {
            return false;
        }
        found = true;
    }
    if (found) {
        lexer->mark_end(lexer);
    }
    return scan_command_text(lexer, found, false);
}

// HEADER_TEXT in HeaderMode, up to a comment or the end of the line.
static bool scan_header_value(TSLexer *lexer) {
    bool found = false;
    for (;;) {
        int32_t c = lexer->lookahead;
        if (lexer->eof(lexer) || is_newline(c)) {
            break;
        }
        advance(lexer);
        if (is_blank(c)) {
            continue;
        }
        if (c == '/' && lexer->lookahead == '/') {
            break;
        }
        lexer->mark_end(lexer);
        found = true;
    }
    return found;
}

// Whether only indentation precedes the lexer on its line.
static inline bool at_line_start(Scanner *scanner, TSLexer *lexer) {
    return lexer->get_column(lexer) == scanner->line_start;
}

static bool scan_body_start(Scanner *scanner, TSLexer *lexer) {
    for (int i = 0; i < 3; i++) {
        if (lexer->lookahead != '-') {
            return false;
        }
        advance(lexer);
    }
    scanner->in_body = true;
    lexer->result_symbol = BODY_START;
    return true;
}

static bool scan_arrow(Scanner *scanner, TSLexer *lexer, const bool *valid_symbols,
                       enum TokenType type) {
    if (!valid_symbols[type]) {
        return false;
    }
    advance(lexer);
    scanner->line_has_arrow = true;
    lexer->result_symbol = (TSSymbol)type;
    return true;
}

// A token in BodyMode: an arrow, the end of the body, or the start of a line.
static bool scan_body(Scanner *scanner, TSLexer *lexer, const bool *valid_symbols) {
    bool found = false;

    if (lexer->lookahead == '-') {
        advance(lexer);
        if (lexer->lookahead == '>') {
            return scan_arrow(scanner, lexer, valid_symbols, SHORTCUT_ARROW);
        }
        found = true;
    } else if (lexer->lookahead == '=') {
        advance(lexer);
        if (lexer->lookahead == '>') {
            return scan_arrow(scanner, lexer, valid_symbols, LINE_GROUP_ARROW);
        }
        if (lexer->lookahead == '=') {
            advance(lexer);
            if (lexer->lookahead == '=') {
                advance(lexer);
                array_clear(&scanner->indents);
                scanner->last_indent = 0;
                scanner->option_content = OPTION_NONE;
                scanner->in_body = false;
                scanner->line_has_arrow = false;
                scanner->in_nomarkup = false;
                lexer->result_symbol = BODY_END;
                return true;
            }
        }
        found = true;
    }

    if (!valid_symbols[TEXT_START]) {
        return false;
    }
    if (found) {
        lexer->mark_end(lexer);
    }
    return scan_line_text(scanner, lexer, valid_symbols, TEXT_START, found, false);
}

void *tree_sitter_yarn_spinner_external_scanner_create(void) {
    return ts_calloc(1, sizeof(Scanner));
}

void tree_sitter_yarn_spinner_external_scanner_destroy(void *payload) {
    Scanner *scanner = (Scanner *)payload;
    array_delete(&scanner->indents);
    ts_free(scanner);
}

unsigned tree_sitter_yarn_spinner_external_scanner_serialize(void *payload, char *buffer) {
    Scanner *scanner = (Scanner *)payload;
    uint16_t fields[] = {scanner->last_indent, scanner->line_start, scanner->pending_dedents};
    unsigned size = 0;

    buffer[size++] = (char)(scanner->in_body | scanner->line_has_arrow << 1 |
                            scanner->line_is_blank << 2 | scanner->pending_blank << 3 |
                            scanner->pending_indent << 4 | scanner->in_nomarkup << 5);
    buffer[size++] = (char)scanner->option_content;
    memcpy(&buffer[size], fields, sizeof(fields));
    size += sizeof(fields);

    if (scanner->indents.size > 0) {
        unsigned indents_size = scanner->indents.size * sizeof(uint16_t);
        memcpy(&buffer[size], scanner->indents.contents, indents_size);
        size += indents_size;
    }
    return size;
}

void tree_sitter_yarn_spinner_external_scanner_deserialize(void *payload, const char *buffer,
                                                           unsigned length) {
    Scanner *scanner = (Scanner *)payload;
    uint16_t fields[3] = {0};
    uint8_t flags = 0;
    unsigned size = 0;

    array_clear(&scanner->indents);
    scanner->option_content = OPTION_NONE;

    if (length > 0) {
        flags = (uint8_t)buffer[size++];
        scanner->option_content = (uint8_t)buffer[size++];
        memcpy(fields, &buffer[size], sizeof(fields));
        size += sizeof(fields);

        uint32_t count = (length - size) / sizeof(uint16_t);
        if (count > 0) {
            array_reserve(&scanner->indents, count);
            memcpy(scanner->indents.contents, &buffer[size], count * sizeof(uint16_t));
            scanner->indents.size = count;
        }
    }

    scanner->in_body = flags & 1;
    scanner->line_has_arrow = flags >> 1 & 1;
    scanner->line_is_blank = flags >> 2 & 1;
    scanner->pending_blank = flags >> 3 & 1;
    scanner->pending_indent = flags >> 4 & 1;
    scanner->in_nomarkup = flags >> 5 & 1;
    scanner->last_indent = fields[0];
    scanner->line_start = fields[1];
    scanner->pending_dedents = fields[2];
}

bool tree_sitter_yarn_spinner_external_scanner_scan(void *payload, TSLexer *lexer,
                                                    const bool *valid_symbols) {
    Scanner *scanner = (Scanner *)payload;
    bool recovering = valid_symbols[ERROR_SENTINEL];

    if (scanner->pending_blank) {
        scanner->pending_blank = false;
        lexer->result_symbol = BLANK_LINE_FOLLOWING_OPTION;
        return true;
    }
    if (scanner->pending_indent) {
        scanner->pending_indent = false;
        while (is_blank(lexer->lookahead)) {
            lexer->advance(lexer, true);
        }
        lexer->result_symbol = INDENT;
        return true;
    }
    if (scanner->pending_dedents > 0) {
        scanner->pending_dedents--;
        lexer->result_symbol = DEDENT;
        return true;
    }

    // An empty token after a keyword, where IsEndOfCommandKeyword holds.
    if (valid_symbols[KEYWORD_END] && !recovering) {
        if (lexer->lookahead != '>' && !is_space(lexer->lookahead)) {
            return false;
        }
        lexer->result_symbol = KEYWORD_END;
        return true;
    }

    // Whitespace belongs to the token where text continues, and is skipped
    // everywhere else.
    bool in_text = !recovering && (valid_symbols[TEXT] || valid_symbols[COMMAND_TEXT]);
    bool space = false;
    while (is_blank(lexer->lookahead)) {
        lexer->advance(lexer, !in_text);
        space = true;
    }

    if (is_newline(lexer->lookahead)) {
        // A newline is hidden in the default mode and in BodyMode, which is
        // where the parser is between statements. It ends a line or a header
        // where the grammar asks for it, and is an error anywhere else.
        if (valid_symbols[NEWLINE]) {
            lexer->result_symbol = NEWLINE;
        } else if (!scanner->in_body || valid_symbols[TEXT_START] || valid_symbols[INDENT] ||
                   valid_symbols[DEDENT] || valid_symbols[BODY_END]) {
            lexer->result_symbol = LINE_BREAK;
        } else {
            return false;
        }
        scan_newline(scanner, lexer);
        return true;
    }

    if (lexer->eof(lexer)) {
        if (scanner->indents.size == 0) {
            return false;
        }
        (void)array_pop(&scanner->indents);
        lexer->result_symbol = DEDENT;
        return true;
    }

    // Every token is valid during error recovery, so the parser state says
    // nothing about the lexer mode. Only the start of a line is unambiguous.
    if (recovering) {
        if (!at_line_start(scanner, lexer)) {
            return false;
        }
        return scanner->in_body ? scan_body(scanner, lexer, valid_symbols)
                                : scan_body_start(scanner, lexer);
    }

    if (valid_symbols[HEADER_VALUE]) {
        lexer->result_symbol = HEADER_VALUE;
        return scan_header_value(lexer);
    }

    // The body delimiters are returned at the start of a line even where the
    // grammar does not expect them, so that an error stays inside its node.
    if (!scanner->in_body) {
        return lexer->lookahead == '-' &&
               (valid_symbols[BODY_START] || at_line_start(scanner, lexer)) &&
               scan_body_start(scanner, lexer);
    }
    if (valid_symbols[TEXT_START] || (lexer->lookahead == '=' && at_line_start(scanner, lexer))) {
        return scan_body(scanner, lexer, valid_symbols);
    }
    if (valid_symbols[TEXT_AFTER_NAME]) {
        return scan_line_text(scanner, lexer, valid_symbols, TEXT_AFTER_NAME, false, false);
    }
    if (valid_symbols[TEXT]) {
        return scan_line_text(scanner, lexer, valid_symbols, TEXT, false, space);
    }
    if (valid_symbols[COMMAND_TEXT_START]) {
        lexer->result_symbol = COMMAND_TEXT_START;
        return scan_command_text_start(lexer);
    }
    if (valid_symbols[COMMAND_TEXT]) {
        lexer->result_symbol = COMMAND_TEXT;
        return scan_command_text(lexer, false, space);
    }
    return false;
}
