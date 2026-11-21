import type { ConditionalClosure, PreprocessorPort } from './ports.ts';
import { trailingComment } from './trailing_comment.ts';

interface Directive {
  keyword: string;
  start: number;
  end: number;
  text: string;
}

interface Frame {
  opening: string;
  openingLine: number;
  openingColumn: number;
  elifBranches: { directive: string; line: number; column: number }[];
  hasElse: boolean;
  elseLine?: number;
  elseColumn?: number;
}

const conditionalKeywords = new Set(['if', 'ifdef', 'ifndef', 'elif', 'elifdef', 'elifndef', 'else', 'endif']);

function skipTrivia(line: string, from: number, startsInBlockComment: boolean): number | undefined {
  let index = from;
  let inBlockComment = startsInBlockComment;
  while (index < line.length) {
    if (inBlockComment) {
      const end = line.indexOf('*/', index);
      if (end < 0) return undefined;
      index = end + 2;
      inBlockComment = false;
    } else if (line[index] === ' ' || line[index] === '\t') {
      index++;
    } else if (line.startsWith('/*', index)) {
      inBlockComment = true;
      index += 2;
    } else {
      break;
    }
  }
  return index;
}

function directiveAtLineStart(line: string, startsInBlockComment: boolean): Directive | undefined {
  let index = skipTrivia(line, 0, startsInBlockComment);
  if (index === undefined) return undefined;
  const hashIndex = index;
  if (line[index++] !== '#') return undefined;
  index = skipTrivia(line, index, false);
  if (index === undefined) return undefined;
  const start = index;
  while (index < line.length && line[index]! >= 'a' && line[index]! <= 'z') index++;
  const keyword = line.slice(start, index);
  const next = line[index] ?? '';
  if (!conditionalKeywords.has(keyword) ||
      (next >= 'a' && next <= 'z') || (next >= 'A' && next <= 'Z') ||
      (next >= '0' && next <= '9') || next === '_') return undefined;
  return { keyword, start: hashIndex, end: index, text: `#${keyword} ${line.slice(index).trim()}`.trim() };
}

function advanceLexicalState(line: string, state: { blockComment: boolean; rawEnd: string }): void {
  for (let index = 0; index < line.length;) {
    if (state.rawEnd) {
      const end = line.indexOf(state.rawEnd, index);
      if (end < 0) return;
      index = end + state.rawEnd.length;
      state.rawEnd = '';
    } else if (state.blockComment) {
      const end = line.indexOf('*/', index);
      if (end < 0) return;
      index = end + 2;
      state.blockComment = false;
    } else if (line.startsWith('//', index)) {
      return;
    } else if (line.startsWith('/*', index)) {
      state.blockComment = true;
      index += 2;
    } else if (line.startsWith('R"', index)) {
      const open = line.indexOf('(', index + 2);
      if (open < 0) return;
      state.rawEnd = `)${line.slice(index + 2, open)}"`;
      index = open + 1;
    } else if (line[index] === '"' || line[index] === "'") {
      const quote = line[index++];
      while (index < line.length) {
        if (line[index] === '\\') index += 2;
        else if (line[index++] === quote) break;
      }
    } else {
      index++;
    }
  }
}

/** Parse all physical preprocessing directives, including C++ parser error regions. */
export function preprocessor(): PreprocessorPort {
  return {
    conditionals(source: string, path?: string): ConditionalClosure[] {
      const result: ConditionalClosure[] = [];
      const stack: Frame[] = [];
      const lexical = { blockComment: false, rawEnd: '' };
      const location = (row: number) => path ? `${path}:${row + 1}` : `line ${row + 1}`;
      let offset = 0;
      let continued = false;
      for (const [row, physicalLine] of source.split('\n').entries()) {
        const line = physicalLine.replace(/\r$/, '');
        const directive = !continued && !lexical.rawEnd
          ? directiveAtLineStart(line, lexical.blockComment) : undefined;
        if (directive) {
          if (directive.keyword === 'if' || directive.keyword === 'ifdef' || directive.keyword === 'ifndef') {
            stack.push({ opening: directive.text, openingLine: row + 1,
              openingColumn: directive.start + 1, elifBranches: [], hasElse: false });
          } else if (directive.keyword === 'else') {
            const frame = stack.at(-1);
            if (!frame) throw new Error(`Unmatched #else at ${location(row)}`);
            if (frame.hasElse) throw new Error(`Duplicate #else at ${location(row)}`);
            frame.hasElse = true;
            frame.elseLine = row + 1;
            frame.elseColumn = directive.start + 1;
          } else if (directive.keyword === 'elif' || directive.keyword === 'elifdef' || directive.keyword === 'elifndef') {
            const frame = stack.at(-1);
            if (!frame) throw new Error(`Unmatched #${directive.keyword} at ${location(row)}`);
            if (frame.hasElse) throw new Error(`#${directive.keyword} after #else at ${location(row)}`);
            frame.elifBranches.push({ directive: directive.text,
              line: row + 1, column: directive.start + 1 });
          } else {
            const frame = stack.pop();
            if (!frame) throw new Error(`Unmatched #endif at ${location(row)}`);
            const endIndex = offset + directive.end;
            result.push({
              line: row + 1,
              column: directive.start + 1,
              startIndex: offset + directive.start,
              endIndex,
              comment: trailingComment(source, endIndex),
              opening: frame.opening,
              openingLine: frame.openingLine,
              openingColumn: frame.openingColumn,
              elifBranches: frame.elifBranches,
              hasElse: frame.hasElse,
              elseLine: frame.elseLine,
              elseColumn: frame.elseColumn,
            });
          }
        }
        advanceLexicalState(line, lexical);
        continued = line.trimEnd().endsWith('\\');
        offset += physicalLine.length + 1;
      }
      if (stack.length) {
        const frame = stack.at(-1)!;
        throw new Error(`Unclosed ${frame.opening} at ${path ? `${path}:${frame.openingLine}` : `line ${frame.openingLine}`}`);
      }
      return result;
    },
  };
}
