# Simple (`.si`) Language Support for VS Code

Provides syntax highlighting (TextMate grammar), `#` line comments, auto-closing brackets/quotes, smart indentation, and 100+ autocompletion snippets for the **Simple (`.si`)** game scripting language.

## Local Installation (Windows / Linux / macOS)

Copy the `vscode-si` folder into your IDE's extensions directory and reload the window (`Ctrl+Shift+P` → **Developer: Reload Window**):

- **VS Code (Windows PowerShell):**
  ```powershell
  Copy-Item -Recurse -Force .\vscode-si "$env:USERPROFILE\.vscode\extensions\emersonfeernandes.simple-lang-0.2.0"
  ```
- **VS Code (Linux / macOS):**
  ```bash
  cp -r ./vscode-si ~/.vscode/extensions/emersonfeernandes.simple-lang-0.2.0
  ```

## Packaging a `.vsix` for GitHub Releases / Marketplace

```bash
cd vscode-si
npx @vscode/vsce package
```

This creates `simple-lang-0.2.0.vsix`, which anyone can install via **Extensions → `...` → Install from VSIX...**.
