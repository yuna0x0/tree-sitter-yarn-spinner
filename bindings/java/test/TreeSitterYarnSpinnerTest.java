import com.yuna0x0.jtreesitter.yarnspinner.TreeSitterYarnSpinner;
import io.github.treesitter.jtreesitter.Language;
import org.junit.jupiter.api.Test;

import static org.junit.jupiter.api.Assertions.assertDoesNotThrow;

public class TreeSitterYarnSpinnerTest {
    @Test
    public void testCanLoadLanguage() {
        assertDoesNotThrow(() -> new Language(TreeSitterYarnSpinner.language()));
    }
}
