import { isDeepStrictEqual } from 'node:util';
import { parse, stringify } from 'smol-toml';

const maxLineLength = 120;
const length = (line: string) => [...line].length;

function literal(value: unknown): string {
  const encoded = stringify({ value }).trimEnd();
  const separator = encoded.indexOf(' = ');
  if (separator < 0 || encoded.includes('\n'))
    throw new Error('Expected a single-line TOML scalar');
  return encoded.slice(separator + 3);
}

function stringTokens(encoded: string): string[] {
  const tokens: string[] = [];
  for (let index = 0; index < encoded.length;) {
    if (encoded[index] === '\\') {
      const escape = encoded[index + 1];
      const size = escape === 'u' ? 6 : escape === 'U' ? 10 : 2;
      tokens.push(encoded.slice(index, index + size));
      index += size;
    } else {
      const codePoint = encoded.codePointAt(index);
      if (codePoint === undefined) throw new Error('Invalid TOML string');
      const token = String.fromCodePoint(codePoint);
      tokens.push(token);
      index += token.length;
    }
  }
  return tokens;
}

function multilineString(prefix: string, value: string, continuationIndent: string, suffix = ''): string[] {
  const quoted = literal(value);
  if (!quoted.startsWith('"') || !quoted.endsWith('"'))
    throw new Error('Expected a TOML basic string');
  const tokens = stringTokens(quoted.slice(1, -1));
  const lines: string[] = [];
  let currentPrefix = `${prefix}"""`;
  let cursor = 0;
  while (cursor < tokens.length) {
    let end = cursor;
    let content = '';
    while (end < tokens.length &&
           length(`${currentPrefix}${content}${tokens[end]}"""${suffix}`) <= maxLineLength) {
      content += tokens[end];
      end++;
    }
    if (end === tokens.length) {
      lines.push(`${currentPrefix}${content}"""${suffix}`);
      return lines;
    }
    if (end === cursor) throw new Error('TOML string token exceeds the line limit');
    for (let index = end - 1; index >= cursor; index--) {
      if (tokens[index] === ' ') {
        end = index + 1;
        break;
      }
    }
    lines.push(`${currentPrefix}${tokens.slice(cursor, end).join('')}\\`);
    cursor = end;
    currentPrefix = continuationIndent;
    if (tokens[cursor] === ' ') tokens[cursor] = '\\u0020';
  }
  lines.push(`${currentPrefix}"""${suffix}`);
  return lines;
}

function multilineArray(key: string, values: unknown[]): string[] {
  const lines = [`${key} = [`];
  let current = '';
  const flush = () => {
    if (current) lines.push(current);
    current = '';
  };
  for (const value of values) {
    const element = literal(value);
    const candidate = current ? `${current} ${element},` : `  ${element},`;
    if (length(candidate) <= maxLineLength) {
      current = candidate;
      continue;
    }
    flush();
    if (length(`  ${element},`) <= maxLineLength) {
      current = `  ${element},`;
    } else if (typeof value === 'string') {
      lines.push(...multilineString('  ', value, '    ', ','));
    } else {
      throw new Error(`TOML array element exceeds ${maxLineLength} characters`);
    }
  }
  flush();
  lines.push(']');
  return lines;
}

function formatToml(source: string): string {
  const lines: string[] = [];
  for (const line of source.trimEnd().split('\n')) {
    if (length(line) <= maxLineLength) {
      lines.push(line);
      continue;
    }
    const match = /^([A-Za-z0-9_-]+) = (.*)$/.exec(line);
    if (!match) throw new Error(`Cannot wrap TOML line: ${line.slice(0, 40)}`);
    const [, key] = match;
    const parsed = parse(line) as Record<string, unknown>;
    const value = parsed[key];
    if (Array.isArray(value)) lines.push(...multilineArray(key, value));
    else if (typeof value === 'string') lines.push(...multilineString(`${key} = `, value, '  '));
    else throw new Error(`Cannot wrap TOML value for '${key}'`);
  }
  const formatted = lines.join('\n') + '\n';
  for (const line of lines)
    if (length(line) > maxLineLength) throw new Error('Generated TOML exceeds 120 characters per line');
  if (!isDeepStrictEqual(parse(formatted), parse(source)))
    throw new Error('TOML formatting changed the generated data');
  return formatted;
}

/** Stringify metadata as TOML with a strict 120-character line limit. */
export function stringifyToml(value: Record<string, unknown>): string {
  return formatToml(stringify(value).trimEnd() + '\n');
}
