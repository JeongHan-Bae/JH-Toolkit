import type { CMakeAstPort, CMakeCommand, CMakeLexerPort, CMakeNode, CMakeSyntaxNode } from './cmake_ast.ts';

const simpleEscapes = new Set([';', '"', '(', ')', '#', '\\', ' ']);

function unescapeArgument(node: CMakeSyntaxNode, quoted = false): string {
  const base = node.startIndex + (quoted ? 1 : 0);
  const text = quoted ? node.text.slice(1, -1) : node.text;
  const escapes: CMakeSyntaxNode[] = [];
  function collect(current: CMakeSyntaxNode): void {
    if (current.kind === 'escape_sequence') escapes.push(current);
    else for (const child of current.children) collect(child);
  }
  collect(node);
  let result = '';
  let cursor = 0;
  for (const escape of escapes) {
    const start = escape.startIndex - base;
    result += text.slice(cursor, start);
    const value = escape.text;
    if (value === '\\\n' || value === '\\\r\n') { /* CMake line continuation */ }
    else if (value.length === 2 && value[0] === '\\' && simpleEscapes.has(value[1])) result += value[1];
    else result += value;
    cursor = escape.endIndex - base;
  }
  return result + text.slice(cursor);
}

function argumentsOf(node: CMakeSyntaxNode): string[] {
  const list = node.children.find(child => child.kind === 'argument_list');
  return list?.children.filter(child => child.kind === 'argument').map(argument => {
    const value = argument.children[0];
    if (!value) return '';
    if (value.kind === 'quoted_argument') return unescapeArgument(value, true);
    if (value.kind === 'bracket_argument')
      return value.children.find(child => child.kind === 'bracket_argument_content')?.text.replace(/^\n/, '') ?? '';
    return unescapeArgument(value);
  }) ?? [];
}

function commandOf(node: CMakeSyntaxNode): CMakeCommand {
  const name = node.kind === 'normal_command'
    ? node.children.find(child => child.kind === 'identifier')?.text.toLowerCase()
    : node.kind.slice(0, -'_command'.length);
  if (!name) throw new Error(`CMake command name missing at line ${node.line}`);
  return { name, args: argumentsOf(node), line: node.line };
}

function lower(node: CMakeSyntaxNode): CMakeNode[] {
  if (node.kind === 'if_condition') {
    const branches: { predicate: string; body: CMakeNode[] }[] = [];
    let elseBody: CMakeNode[] | undefined;
    for (let index = 0; index < node.children.length; index++) {
      const child = node.children[index];
      if (child.kind === 'if_command' || child.kind === 'elseif_command') {
        const body = node.children[index + 1];
        branches.push({ predicate: argumentsOf(child).join(' '), body: body?.kind === 'body' ? lower(body) : [] });
      } else if (child.kind === 'else_command') {
        const body = node.children[index + 1];
        elseBody = body?.kind === 'body' ? lower(body) : [];
      }
    }
    return [{ kind: 'if', branches, ...(elseBody ? { elseBody } : {}) }];
  }
  if (node.kind === 'foreach_loop' || node.kind === 'while_loop') {
    const name = node.kind === 'foreach_loop' ? 'foreach' : 'while';
    const command = node.children.find(child => child.kind === `${name}_command`);
    const body = node.children.find(child => child.kind === 'body');
    return [{ kind: 'loop', name, args: command ? argumentsOf(command) : [], body: body ? lower(body) : [] }];
  }
  if (node.kind === 'function_def' || node.kind === 'macro_def') {
    const body = node.children.find(child => child.kind === 'body');
    return [{ kind: 'definition', body: body ? lower(body) : [] }];
  }
  if (node.kind === 'normal_command') return [{ kind: 'command', command: commandOf(node) }];
  return node.children.flatMap(lower);
}

/** Map the lexer tree into command and control-flow AST nodes. */
export function createCMakeParser(lexer: CMakeLexerPort): CMakeAstPort {
  return { parse(source, filename) { return lower(lexer.lex(source, filename)); } };
}
