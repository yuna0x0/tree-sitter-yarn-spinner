/**
 * @file Tree-sitter grammar for Yarn Spinner
 * @author yuna0x0 <yuna@yuna0x0.com>
 * @license MIT
 */

/// <reference types="tree-sitter-cli/dsl" />
// @ts-check

// IDENTIFIER_HEAD and IDENTIFIER_CHARACTER from YarnSpinnerLexer.g4. U+FEFF is
// left out so that a byte order mark is not lexed as part of an identifier.
const ID_HEAD =
  "a-zA-Z_" +
  "\\u00A8\\u00AA\\u00AD\\u00AF\\u00B2-\\u00B5\\u00B7-\\u00BA" +
  "\\u00BC-\\u00BE\\u00C0-\\u00D6\\u00D8-\\u00F6\\u00F8-\\u00FF" +
  "\\u0100-\\u02FF\\u0370-\\u167F\\u1681-\\u180D\\u180F-\\u1DBF" +
  "\\u1E00-\\u1FFF" +
  "\\u200B-\\u200D\\u202A-\\u202E\\u203F-\\u2040\\u2054\\u2060-\\u206F" +
  "\\u2070-\\u20CF\\u2100-\\u218F\\u2460-\\u24FF\\u2776-\\u2793" +
  "\\u2C00-\\u2DFF\\u2E80-\\u2FFF" +
  "\\u3004-\\u3007\\u3021-\\u302F\\u3031-\\u303F\\u3040-\\uD7FF" +
  "\\uF900-\\uFD3D\\uFD40-\\uFDCF\\uFDF0-\\uFE1F\\uFE30-\\uFE44" +
  "\\uFE47-\\uFEFE\\uFF00-\\uFFFD" +
  "\\u{10000}-\\u{1FFFD}\\u{20000}-\\u{2FFFD}\\u{30000}-\\u{3FFFD}" +
  "\\u{40000}-\\u{4FFFD}\\u{50000}-\\u{5FFFD}\\u{60000}-\\u{6FFFD}" +
  "\\u{70000}-\\u{7FFFD}\\u{80000}-\\u{8FFFD}\\u{90000}-\\u{9FFFD}" +
  "\\u{A0000}-\\u{AFFFD}\\u{B0000}-\\u{BFFFD}\\u{C0000}-\\u{CFFFD}" +
  "\\u{D0000}-\\u{DFFFD}\\u{E0000}-\\u{EFFFD}";
const ID_TAIL =
  ID_HEAD + "0-9\\u0300-\\u036F\\u1DC0-\\u1DFF\\u20D0-\\u20FF\\uFE20-\\uFE2F";
const ID = `[${ID_HEAD}][${ID_TAIL}]*`;

// Words that ExpressionMode lexes as something other than an identifier.
const EXPRESSION_KEYWORDS = [
  "true",
  "false",
  "to",
  "lte",
  "gte",
  "is",
  "eq",
  "lt",
  "gt",
  "neq",
  "and",
  "or",
  "xor",
  "not",
  "as",
];

const PREC = {
  logical: 1,
  equality: 2,
  comparison: 3,
  additive: 4,
  multiplicative: 5,
  unary: 6,
};

export default grammar({
  name: "yarn_spinner",

  externals: ($) => [
    $._newline,
    $._line_break,
    $._indent,
    $._dedent,
    $._blank_line_following_option,
    "---",
    "===",
    "->",
    "=>",
    $._text_start,
    $._text,
    $._command_text_start,
    $._command_text,
    $.header_value,
    $.character_name,
    $._text_after_name,
    "[",
    $._keyword_end,
    $._error_sentinel,
  ],

  extras: ($) => [/[ \t\uFEFF]/, $._line_break, $.comment],

  word: ($) => $.identifier,

  supertypes: ($) => [$.statement, $.expression],

  // Identifiers outside of expressions are lexed in modes without keywords.
  reserved: {
    expression: (_) => EXPRESSION_KEYWORDS,
    none: (_) => [],
  },

  // A "<<" after the statements of a clause either starts another statement
  // or ends the clause, which is only known from the keyword that follows it.
  conflicts: ($) => [
    [$.if_clause],
    [$.else_if_clause],
    [$.else_clause],
    [$.once_primary_clause],
    [$.once_alternate_clause],
  ],

  rules: {
    source_file: ($) => seq(repeat($.file_hashtag), repeat($.node)),

    file_hashtag: ($) => seq("#", field("text", $.hashtag_text)),

    node: ($) =>
      seq(
        repeat1(choice($.title_header, $.when_header, $.header)),
        "---",
        optional($.body),
        "===",
      ),

    title_header: ($) =>
      seq("title", ":", field("title", $._name), $._newline),

    when_header: ($) =>
      seq("when", ":", $.header_when_expression, $._newline),

    header_when_expression: ($) =>
      choice(
        $.expression,
        "always",
        seq("once", optional(seq("if", $.expression))),
      ),

    header: ($) =>
      seq(
        field("key", $._name),
        ":",
        optional(field("value", $.header_value)),
        $._newline,
      ),

    body: ($) => repeat1($.statement),

    statement: ($) =>
      choice(
        $.line_statement,
        $.if_statement,
        $.set_statement,
        $.shortcut_option_statement,
        $.command_statement,
        $.declare_statement,
        $.enum_statement,
        $.jump_statement,
        $.return_statement,
        $.line_group_statement,
        $.once_statement,
        $.block,
      ),

    block: ($) => seq($._indent, repeat($.statement), $._dedent),

    line_statement: ($) =>
      seq(
        $.line_formatted_text,
        optional($.line_condition),
        repeat($.hashtag),
        $._newline,
      ),

    // The name of a character and the markup are not in the ANTLR grammar,
    // which has them as text. They follow LineParser.cs.
    line_formatted_text: ($) =>
      choice(
        seq(
          field("character", $.character_name),
          ":",
          optional(
            seq(
              choice(alias($._text_after_name, $.text), $._line_item),
              repeat(choice(alias($._text, $.text), $._line_item)),
            ),
          ),
        ),
        seq(
          choice(
            alias($._text_start, $.text),
            alias($._escape_sequence_start, $.escape_sequence),
            $._interpolation,
            $.markup,
          ),
          repeat(choice(alias($._text, $.text), $._line_item)),
        ),
      ),

    _line_item: ($) => choice($.escape_sequence, $._interpolation, $.markup),

    markup: ($) =>
      seq(
        "[",
        choice(
          seq("/", optional(field("name", $._name))),
          seq(
            field("name", $._name),
            optional(seq("=", field("value", $._markup_value))),
            repeat($.markup_property),
            optional("/"),
          ),
        ),
        "]",
      ),

    markup_property: ($) =>
      seq(field("name", $._name), "=", field("value", $._markup_value)),

    _markup_value: ($) =>
      choice(
        $.number,
        alias($._negative_number, $.number),
        $.true,
        $.false,
        $.string,
        $._name,
        $._interpolation,
      ),

    _negative_number: (_) => /-[0-9]+(\.[0-9]+)?/,

    escape_sequence: (_) => token(seq("\\", /[\\<>{}#\/\[\]:]/)),

    // BodyMode has no rule for "\]", so a line cannot start with it.
    _escape_sequence_start: (_) => token(seq("\\", /[\\<>{}#\/\[:]/)),

    _interpolation: ($) => seq("{", $.expression, "}"),

    hashtag: ($) => seq("#", field("text", $.hashtag_text)),

    // An "if" that does not start a statement. IsEndOfCommandKeyword wants
    // whitespace or ">" after it, which the scanner checks for the keyword
    // that starts a statement.
    _if: ($) => seq("if", $._keyword_end),

    hashtag_text: (_) => token(prec(1, /[^ \t\r\n#$<]+/)),

    line_condition: ($) =>
      choice(
        seq("<<", $._if, $.expression, ">>"),
        seq("<<", "once", optional(seq($._if, $.expression)), ">>"),
      ),

    if_statement: ($) =>
      seq(
        $.if_clause,
        repeat($.else_if_clause),
        optional($.else_clause),
        "<<",
        "endif",
        ">>",
      ),

    if_clause: ($) =>
      seq("<<", "if", $.expression, ">>", repeat($.statement)),

    else_if_clause: ($) =>
      seq("<<", "elseif", $.expression, ">>", repeat($.statement)),

    else_clause: ($) => seq("<<", "else", ">>", repeat($.statement)),

    set_statement: ($) =>
      seq(
        "<<",
        "set",
        $.variable,
        field("operator", choice("=", "to", "+=", "-=", "*=", "/=", "%=")),
        $.expression,
        ">>",
      ),

    command_statement: ($) =>
      seq(
        "<<",
        $.command_formatted_text,
        ">>",
        optional(seq(repeat1($.hashtag), $._newline)),
      ),

    command_formatted_text: ($) =>
      seq(
        choice(alias($._command_text_start, $.command_text), $._interpolation),
        repeat(choice(alias($._command_text, $.command_text), $._interpolation)),
      ),

    shortcut_option_statement: ($) =>
      prec.right(
        seq(
          repeat1($.shortcut_option),
          optional($._blank_line_following_option),
        ),
      ),

    shortcut_option: ($) =>
      prec.right(seq("->", $.line_statement, optional($.block))),

    line_group_statement: ($) =>
      prec.right(
        seq(
          repeat1($.line_group_item),
          optional($._blank_line_following_option),
        ),
      ),

    line_group_item: ($) =>
      prec.right(seq("=>", $.line_statement, optional($.block))),

    declare_statement: ($) =>
      seq(
        "<<",
        "declare",
        $.variable,
        choice("=", "to"),
        $.expression,
        optional(seq("as", field("type", $.identifier))),
        ">>",
      ),

    enum_statement: ($) =>
      seq(
        "<<",
        "enum",
        field("name", $._name),
        ">>",
        repeat1($.enum_case_statement),
        "<<",
        "endenum",
        ">>",
      ),

    enum_case_statement: ($) =>
      seq(
        optional($._indent),
        "<<",
        "case",
        field("name", $.identifier),
        optional(
          seq(field("operator", choice("=", "to")), field("value", $._value)),
        ),
        ">>",
        optional($._dedent),
      ),

    jump_statement: ($) =>
      seq(
        "<<",
        choice("jump", "detour"),
        choice(field("destination", $._name), $._interpolation),
        ">>",
      ),

    return_statement: (_) => seq("<<", "return", ">>"),

    once_statement: ($) =>
      seq(
        $.once_primary_clause,
        optional($.once_alternate_clause),
        "<<",
        "endonce",
        ">>",
      ),

    once_primary_clause: ($) =>
      seq(
        "<<",
        "once",
        optional(seq($._if, $.expression)),
        ">>",
        repeat($.statement),
      ),

    once_alternate_clause: ($) =>
      seq("<<", "else", ">>", repeat($.statement)),

    expression: ($) =>
      choice(
        $.parenthesized_expression,
        $.unary_expression,
        $.binary_expression,
        $.number,
        $.true,
        $.false,
        $.variable,
        $.string,
        $.function_call,
        $.type_member_reference,
      ),

    _value: ($) =>
      choice(
        $.number,
        $.true,
        $.false,
        $.variable,
        $.string,
        $.function_call,
        $.type_member_reference,
      ),

    parenthesized_expression: ($) => seq("(", $.expression, ")"),

    unary_expression: ($) =>
      prec.right(
        PREC.unary,
        seq(
          field("operator", choice("-", "!", "not")),
          field("argument", $.expression),
        ),
      ),

    binary_expression: ($) =>
      choice(
        ...[
          [PREC.multiplicative, choice("*", "/", "%")],
          [PREC.additive, choice("+", "-")],
          [
            PREC.comparison,
            choice("<=", ">=", "<", ">", "lte", "gte", "lt", "gt"),
          ],
          [PREC.equality, choice("==", "!=", "is", "eq", "neq")],
          [PREC.logical, choice("and", "&&", "or", "||", "xor", "^")],
        ].map(([precedence, operator]) =>
          prec.left(
            precedence,
            seq(
              field("left", $.expression),
              field("operator", operator),
              field("right", $.expression),
            ),
          ),
        ),
      ),

    function_call: ($) =>
      seq(
        field("function", $.identifier),
        "(",
        optional($.expression),
        repeat(seq(",", $.expression)),
        ")",
      ),

    type_member_reference: ($) =>
      seq(
        optional(field("type", $.identifier)),
        ".",
        field("member", $.identifier),
      ),

    number: (_) => /[0-9]+(\.[0-9]+)?/,

    true: (_) => "true",

    false: (_) => "false",

    string: (_) =>
      token(seq('"', repeat(choice(/[^"\\\r\n]/, /\\["\\]/)), '"')),

    variable: (_) => new RustRegex(`\\$${ID}`),

    identifier: (_) => new RustRegex(ID),

    _name: ($) => reserved("none", $.identifier),

    comment: (_) => token(seq("//", /[^\r\n]*/)),
  },
});
