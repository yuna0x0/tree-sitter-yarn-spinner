using System.Text;
using Antlr4.Runtime;
using Antlr4.Runtime.Tree;
using Yarn.Compiler;

class Collect<T> : IAntlrErrorListener<T>
{
    public List<string> Errors = new();
    public void SyntaxError(TextWriter output, IRecognizer recognizer, T offendingSymbol, int line, int col, string msg, RecognitionException e)
        => Errors.Add($"{line}:{col} {msg}");
}

static class Program
{
    static string Esc(string s) => s.Replace("\\", "\\\\").Replace("\n", "\\n").Replace("\r", "\\r").Replace("\t", "\\t").Replace("\"", "\\\"");

    static void Print(IParseTree t, YarnSpinnerParser p, StringBuilder sb, int depth)
    {
        sb.Append(' ', depth * 2);
        if (t is ITerminalNode term)
        {
            var tok = term.Symbol;
            var name = tok.Type < 0 ? "EOF" : p.Vocabulary.GetSymbolicName(tok.Type);
            var err = t is IErrorNode ? "!ERR " : "";
            sb.Append($"{err}{name} \"{Esc(tok.Text ?? "")}\" [{tok.StartIndex},{tok.StopIndex + 1}]\n");
            return;
        }
        var ctx = (ParserRuleContext)t;
        sb.Append($"({p.RuleNames[ctx.RuleIndex]}\n");
        for (int i = 0; i < t.ChildCount; i++) Print(t.GetChild(i), p, sb, depth + 1);
        sb.Append(' ', depth * 2);
        sb.Append(")\n");
    }

    static int Main(string[] args)
    {
        bool tokens = args.Contains("--tokens");
        bool tree = args.Contains("--tree");
        int bad = 0;
        foreach (var path in args.Where(a => !a.StartsWith("--")))
        {
            var text = File.ReadAllText(path);
            var lexer = new YarnSpinnerLexer(CharStreams.fromString(text));
            var lexErrors = new Collect<int>();
            lexer.RemoveErrorListeners();
            lexer.AddErrorListener(lexErrors);
            var stream = new CommonTokenStream(lexer);
            var parser = new YarnSpinnerParser(stream);
            var parseErrors = new Collect<IToken>();
            parser.RemoveErrorListeners();
            parser.AddErrorListener(parseErrors);
            ParserRuleContext root;
            try { root = parser.dialogue(); }
            catch (Exception e)
            {
                Console.WriteLine($"== {path}\tFAIL\tthrew {e.GetType().Name}");
                bad++;
                continue;
            }
            // The dialogue rule has no EOF, so input after the last node is left unread.
            if (stream.LA(1) != TokenConstants.EOF)
                parseErrors.Errors.Add($"{stream.LT(1).Line}:{stream.LT(1).Column} input left after the last node");
            bool ok = lexErrors.Errors.Count == 0 && parseErrors.Errors.Count == 0;
            if (!ok) bad++;
            Console.WriteLine($"== {path}\t{(ok ? "OK" : "FAIL")}\tlex={lexErrors.Errors.Count}\tparse={parseErrors.Errors.Count}");
            foreach (var e in lexErrors.Errors.Take(5)) Console.WriteLine($"   lex   {e}");
            foreach (var e in parseErrors.Errors.Take(5)) Console.WriteLine($"   parse {e}");
            if (tokens)
            {
                stream.Fill();
                foreach (var tok in stream.GetTokens())
                {
                    var name = tok.Type < 0 ? "EOF" : lexer.Vocabulary.GetSymbolicName(tok.Type);
                    Console.WriteLine($"   {tok.Line,3}:{tok.Column,-3} ch{tok.Channel} {name,-28} \"{Esc(tok.Text ?? "")}\"");
                }
            }
            if (tree)
            {
                var sb = new StringBuilder();
                Print(root, parser, sb, 0);
                Console.Write(sb.ToString());
            }
        }
        return bad == 0 ? 0 : 1;
    }
}
