(node
  (title_header
    title: (identifier) @name)) @definition.function

(jump_statement
  destination: (identifier) @name) @reference.call

(function_call
  function: (identifier) @name) @reference.call
