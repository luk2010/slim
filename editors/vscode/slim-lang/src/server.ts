import {
  createConnection,
  TextDocuments,
  ProposedFeatures,
  InitializeParams,
  InitializeResult,
  TextDocumentSyncKind,
  Diagnostic,
  DiagnosticSeverity,
  CompletionItem,
  CompletionItemKind,
  Hover,
  MarkupKind,
  Position,
  Range,
  SymbolInformation,
  SymbolKind,
  DocumentSymbol,
  Location,
  TextDocumentPositionParams,
  DefinitionParams,
  DocumentSymbolParams,
  CompletionParams,
} from "vscode-languageserver/node";

import { TextDocument } from "vscode-languageserver-textdocument";

// ---------------------------------------------------------------------------
// Connection & document manager
// ---------------------------------------------------------------------------

const connection = createConnection(ProposedFeatures.all);
const documents = new TextDocuments(TextDocument);

// ---------------------------------------------------------------------------
// Per-document symbol tables (populated on each validate pass)
// ---------------------------------------------------------------------------

interface SymbolEntry {
  name: string;
  kind: SymbolKind;
  range: Range;
  selectionRange: Range;
  detail?: string;
  children?: SymbolEntry[];
  containerName?: string;
}

interface DefinitionEntry {
  name: string;
  uri: string;
  range: Range;
}

const documentSymbols = new Map<string, SymbolEntry[]>();
const documentDefinitions = new Map<string, DefinitionEntry[]>();

// ---------------------------------------------------------------------------
// Slim keywords & built-in types for completions
// ---------------------------------------------------------------------------

const KEYWORDS = [
  "func",
  "var",
  "let",
  "return",
  "if",
  "else",
  "for",
  "while",
  "struct",
  "module",
  "import",
  "export",
  "true",
  "false",
  "void",
  "const",
  "class",
  "public",
  "protected",
  "private",
  "virtual",
  "override",
  "init",
  "deinit",
  "typedef",
  "this",
  "super",
  "extern",
  "in",
  "out",
  "inout",
  "uniform",
  "buffer",
  "vertex",
  "fragment",
  "compute",
  "kernel",
];

const BUILTIN_TYPES = [
  "int",
  "float",
  "bool",
  "string",
  "void",
  "vec2",
  "vec3",
  "vec4",
  "mat2",
  "mat3",
  "mat4",
];

const STDLIB_FUNCTIONS = [
  { name: "print", detail: "func print(...) -> void" },
  { name: "println", detail: "func println(...) -> void" },
  { name: "alloc", detail: "func alloc(size: int) -> int" },
  { name: "free", detail: "func free(ptr: int) -> void" },
  { name: "sizeof", detail: "func sizeof(val: any) -> int" },
  { name: "assert", detail: "func assert(cond: bool, msg: string) -> void" },
];

// ---------------------------------------------------------------------------
// Initialization
// ---------------------------------------------------------------------------

connection.onInitialize((_params: InitializeParams): InitializeResult => {
  return {
    capabilities: {
      textDocumentSync: TextDocumentSyncKind.Incremental,
      completionProvider: {
        triggerCharacters: [".", "<", "@"],
      },
      hoverProvider: true,
      definitionProvider: true,
      documentSymbolProvider: true,
    },
  };
});

// ---------------------------------------------------------------------------
// Validation (basic lexical checks + symbol extraction)
// ---------------------------------------------------------------------------

documents.onDidChangeContent((change) => {
  validateDocument(change.document);
});

function validateDocument(doc: TextDocument): void {
  const text = doc.getText();
  const lines = text.split(/\r?\n/);
  const diagnostics: Diagnostic[] = [];
  const symbols: SymbolEntry[] = [];
  const definitions: DefinitionEntry[] = [];

  // Track brace balance
  let braceDepth = 0;

  for (let i = 0; i < lines.length; i++) {
    const line = lines[i];

    // --- Brace balance ---
    for (const ch of line) {
      if (ch === "{") braceDepth++;
      if (ch === "}") braceDepth--;
    }

    // --- Unclosed strings ---
    {
      let inStr = false;
      let escaped = false;
      for (let c = 0; c < line.length; c++) {
        const ch = line[c];
        if (escaped) {
          escaped = false;
          continue;
        }
        if (ch === "\\" && inStr) {
          escaped = true;
          continue;
        }
        if (ch === '"') inStr = !inStr;
        // skip line comments
        if (!inStr && ch === "/" && c + 1 < line.length && line[c + 1] === "/")
          break;
      }
      if (inStr) {
        diagnostics.push({
          severity: DiagnosticSeverity.Error,
          range: Range.create(i, 0, i, line.length),
          message: "Unterminated string literal.",
          source: "slim",
        });
      }
    }

    // --- Extract symbols: func ---
    {
      const funcRe =
        /\b(func)\s+([a-zA-Z_][a-zA-Z0-9_]*)\s*(?:<[^>]*>)?\s*\(/g;
      let m: RegExpExecArray | null;
      while ((m = funcRe.exec(line)) !== null) {
        const name = m[2];
        const col = m.index + m[1].length + (m[0].indexOf(name) - m[1].length);
        const nameStart = m[0].indexOf(name) + m.index;
        const entry: SymbolEntry = {
          name,
          kind: SymbolKind.Function,
          range: Range.create(i, m.index, i, m.index + m[0].length),
          selectionRange: Range.create(i, nameStart, i, nameStart + name.length),
          detail: extractLineSignature(line),
        };
        symbols.push(entry);
        definitions.push({
          name,
          uri: doc.uri,
          range: Range.create(i, nameStart, i, nameStart + name.length),
        });
      }
    }

    // --- Extract symbols: class / struct / module ---
    {
      const declRe =
        /\b(class|struct|module)\s+([a-zA-Z_][a-zA-Z0-9_]*)/g;
      let m: RegExpExecArray | null;
      while ((m = declRe.exec(line)) !== null) {
        const keyword = m[1];
        const name = m[2];
        const nameStart = m.index + m[0].indexOf(name);
        const kind =
          keyword === "class"
            ? SymbolKind.Class
            : keyword === "struct"
            ? SymbolKind.Struct
            : SymbolKind.Module;
        symbols.push({
          name,
          kind,
          range: Range.create(i, m.index, i, m.index + m[0].length),
          selectionRange: Range.create(i, nameStart, i, nameStart + name.length),
        });
        definitions.push({
          name,
          uri: doc.uri,
          range: Range.create(i, nameStart, i, nameStart + name.length),
        });
      }
    }

    // --- Extract symbols: var / let ---
    {
      const varRe = /\b(var|let)\s+([a-zA-Z_][a-zA-Z0-9_]*)/g;
      let m: RegExpExecArray | null;
      while ((m = varRe.exec(line)) !== null) {
        const name = m[2];
        const nameStart = m.index + m[0].indexOf(name);
        symbols.push({
          name,
          kind: SymbolKind.Variable,
          range: Range.create(i, m.index, i, m.index + m[0].length),
          selectionRange: Range.create(i, nameStart, i, nameStart + name.length),
        });
        definitions.push({
          name,
          uri: doc.uri,
          range: Range.create(i, nameStart, i, nameStart + name.length),
        });
      }
    }

    // --- Extract symbols: typedef ---
    {
      const tdRe = /\btypedef\s+([a-zA-Z_][a-zA-Z0-9_]*)/g;
      let m: RegExpExecArray | null;
      while ((m = tdRe.exec(line)) !== null) {
        const name = m[1];
        const nameStart = m.index + m[0].indexOf(name);
        symbols.push({
          name,
          kind: SymbolKind.TypeParameter,
          range: Range.create(i, m.index, i, m.index + m[0].length),
          selectionRange: Range.create(i, nameStart, i, nameStart + name.length),
        });
        definitions.push({
          name,
          uri: doc.uri,
          range: Range.create(i, nameStart, i, nameStart + name.length),
        });
      }
    }

    // --- Extract symbols: extern ---
    {
      const extRe =
        /\bextern\s+"[^"]*"(?:\s+"[^"]*")?\s+func\s+([a-zA-Z_][a-zA-Z0-9_]*)/g;
      let m: RegExpExecArray | null;
      while ((m = extRe.exec(line)) !== null) {
        const name = m[1];
        const nameStart = m.index + m[0].indexOf(name);
        symbols.push({
          name,
          kind: SymbolKind.Function,
          range: Range.create(i, m.index, i, m.index + m[0].length),
          selectionRange: Range.create(i, nameStart, i, nameStart + name.length),
          detail: "extern",
        });
        definitions.push({
          name,
          uri: doc.uri,
          range: Range.create(i, nameStart, i, nameStart + name.length),
        });
      }
    }
  }

  // Unbalanced braces
  if (braceDepth > 0) {
    diagnostics.push({
      severity: DiagnosticSeverity.Error,
      range: Range.create(lines.length - 1, 0, lines.length - 1, 0),
      message: `Unmatched opening brace(s): ${braceDepth} unclosed.`,
      source: "slim",
    });
  } else if (braceDepth < 0) {
    diagnostics.push({
      severity: DiagnosticSeverity.Error,
      range: Range.create(lines.length - 1, 0, lines.length - 1, 0),
      message: `Unmatched closing brace(s): ${-braceDepth} extra.`,
      source: "slim",
    });
  }

  documentSymbols.set(doc.uri, symbols);
  documentDefinitions.set(doc.uri, definitions);
  connection.sendDiagnostics({ uri: doc.uri, diagnostics });
}

function extractLineSignature(line: string): string {
  // Return a trimmed version of the line as a "signature"
  return line.trim();
}

// ---------------------------------------------------------------------------
// Completion
// ---------------------------------------------------------------------------

connection.onCompletion((_params: CompletionParams): CompletionItem[] => {
  const items: CompletionItem[] = [];

  // Keywords
  for (const kw of KEYWORDS) {
    items.push({
      label: kw,
      kind: CompletionItemKind.Keyword,
    });
  }

  // Built-in types
  for (const t of BUILTIN_TYPES) {
    items.push({
      label: t,
      kind: CompletionItemKind.TypeParameter,
      detail: "built-in type",
    });
  }

  // Stdlib
  for (const fn of STDLIB_FUNCTIONS) {
    items.push({
      label: fn.name,
      kind: CompletionItemKind.Function,
      detail: fn.detail,
    });
  }

  // Symbols from the current document
  const docSyms = documentSymbols.get(_params.textDocument.uri);
  if (docSyms) {
    for (const s of docSyms) {
      items.push({
        label: s.name,
        kind: symbolKindToCompletionKind(s.kind),
        detail: s.detail,
      });
    }
  }

  return items;
});

function symbolKindToCompletionKind(sk: SymbolKind): CompletionItemKind {
  switch (sk) {
    case SymbolKind.Function:
      return CompletionItemKind.Function;
    case SymbolKind.Class:
      return CompletionItemKind.Class;
    case SymbolKind.Struct:
      return CompletionItemKind.Struct;
    case SymbolKind.Module:
      return CompletionItemKind.Module;
    case SymbolKind.Variable:
      return CompletionItemKind.Variable;
    case SymbolKind.TypeParameter:
      return CompletionItemKind.TypeParameter;
    default:
      return CompletionItemKind.Text;
  }
}

// ---------------------------------------------------------------------------
// Hover
// ---------------------------------------------------------------------------

connection.onHover(
  (params: TextDocumentPositionParams): Hover | null => {
    const doc = documents.get(params.textDocument.uri);
    if (!doc) return null;

    const word = getWordAtPosition(doc, params.position);
    if (!word) return null;

    // Check keywords
    if (KEYWORDS.includes(word)) {
      return {
        contents: {
          kind: MarkupKind.Markdown,
          value: `**keyword** \`${word}\``,
        },
      };
    }

    // Check built-in types
    if (BUILTIN_TYPES.includes(word)) {
      return {
        contents: {
          kind: MarkupKind.Markdown,
          value: `**type** \`${word}\` — built-in Slim type`,
        },
      };
    }

    // Check stdlib functions
    const stdFn = STDLIB_FUNCTIONS.find((f) => f.name === word);
    if (stdFn) {
      return {
        contents: {
          kind: MarkupKind.Markdown,
          value: `**stdlib** \`${stdFn.detail}\``,
        },
      };
    }

    // Check document symbols
    const defs = documentDefinitions.get(params.textDocument.uri);
    if (defs) {
      const def = defs.find((d) => d.name === word);
      if (def) {
        const docText = doc.getText();
        const lines = docText.split(/\r?\n/);
        const lineText = lines[def.range.start.line]?.trim() ?? "";
        return {
          contents: {
            kind: MarkupKind.Markdown,
            value: `\`\`\`slim\n${lineText}\n\`\`\``,
          },
        };
      }
    }

    return null;
  }
);

// ---------------------------------------------------------------------------
// Go-to-definition
// ---------------------------------------------------------------------------

connection.onDefinition(
  (params: DefinitionParams): Location | null => {
    const doc = documents.get(params.textDocument.uri);
    if (!doc) return null;

    const word = getWordAtPosition(doc, params.position);
    if (!word) return null;

    // Search definitions in all open documents
    for (const [uri, defs] of documentDefinitions) {
      const def = defs.find((d) => d.name === word);
      if (def) {
        return Location.create(uri, def.range);
      }
    }

    return null;
  }
);

// ---------------------------------------------------------------------------
// Document Symbols (outline)
// ---------------------------------------------------------------------------

connection.onDocumentSymbol(
  (params: DocumentSymbolParams): DocumentSymbol[] => {
    const syms = documentSymbols.get(params.textDocument.uri);
    if (!syms) return [];

    return syms.map((s) => ({
      name: s.name,
      kind: s.kind,
      range: s.range,
      selectionRange: s.selectionRange,
      detail: s.detail,
      children: [],
    }));
  }
);

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

function getWordAtPosition(
  doc: TextDocument,
  pos: Position
): string | null {
  const text = doc.getText();
  const offset = doc.offsetAt(pos);

  // Scan backwards to find word start
  let start = offset;
  while (start > 0 && /[a-zA-Z0-9_]/.test(text[start - 1])) {
    start--;
  }
  // Scan forwards to find word end
  let end = offset;
  while (end < text.length && /[a-zA-Z0-9_]/.test(text[end])) {
    end++;
  }

  if (start === end) return null;
  return text.substring(start, end);
}

// ---------------------------------------------------------------------------
// Clean up closed documents
// ---------------------------------------------------------------------------

documents.onDidClose((e) => {
  documentSymbols.delete(e.document.uri);
  documentDefinitions.delete(e.document.uri);
  connection.sendDiagnostics({ uri: e.document.uri, diagnostics: [] });
});

// ---------------------------------------------------------------------------
// Start
// ---------------------------------------------------------------------------

documents.listen(connection);
connection.listen();
