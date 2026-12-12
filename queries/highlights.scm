(comment) @comment

[
  "title"
  "when"
  "always"
  "if"
  "elseif"
  "else"
  "endif"
  "once"
  "endonce"
  "set"
  "declare"
  "as"
  "enum"
  "case"
  "endenum"
  "jump"
  "detour"
  "return"
] @keyword

[
  "and"
  "or"
  "xor"
  "not"
  "is"
  "eq"
  "neq"
  "lt"
  "lte"
  "gt"
  "gte"
  "to"
] @keyword.operator

[
  "="
  "+="
  "-="
  "*="
  "/="
  "%="
  "+"
  "-"
  "*"
  "%"
  "=="
  "!="
  "<"
  "<="
  ">"
  ">="
  "&&"
  "||"
  "^"
  "!"
] @operator

(binary_expression
  operator: "/" @operator)

[
  "<<"
  ">>"
  "("
  ")"
  "["
  "]"
] @punctuation.bracket

[
  "{"
  "}"
  "->"
  "=>"
  "---"
  "==="
] @punctuation.special

[
  ":"
  ","
  "."
] @punctuation.delimiter

(title_header
  title: (identifier) @function)

(jump_statement
  destination: (identifier) @function)

(header
  key: (identifier) @property)

(header_value) @string

(character_name) @label

(markup
  "/" @punctuation.delimiter)

(markup
  name: (identifier) @tag)

(markup
  value: (identifier) @string)

(markup_property
  name: (identifier) @property)

(markup_property
  value: (identifier) @string)

(file_hashtag) @attribute

(hashtag) @attribute

(escape_sequence) @string.escape

(command_text) @function.macro

(variable) @variable

(number) @number

(string) @string

[
  (true)
  (false)
] @constant.builtin

(function_call
  function: (identifier) @function)

(enum_statement
  name: (identifier) @type)

(enum_case_statement
  name: (identifier) @constant)

(declare_statement
  type: (identifier) @type)

(type_member_reference
  type: (identifier) @type)

(type_member_reference
  member: (identifier) @constant)
