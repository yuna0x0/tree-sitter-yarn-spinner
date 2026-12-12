using Yarn.Markup;

// Reads lines of text. For each, prints the token types of the markup lexer
// and the diagnostics of the markup parser.
class Program
{
    static int Main(string[] args)
    {
        var parser = new LineParser();
        string? line;
        while ((line = Console.In.ReadLine()) != null)
        {
            try
            {
                var tokens = parser.LexMarkup(line);
                var types = string.Join(" ", tokens.Select(t => t.Type.ToString()));
                var result = parser.BuildMarkupTreeFromTokens(tokens, line.Normalize());
                var diags = string.Join(" | ", result.diagnostics.Select(d => d.Message));
                Console.WriteLine($"{types}\t{diags}");
            }
            catch (Exception e)
            {
                Console.WriteLine($"Error\tException {e.GetType().Name}");
            }
        }
        return 0;
    }
}
