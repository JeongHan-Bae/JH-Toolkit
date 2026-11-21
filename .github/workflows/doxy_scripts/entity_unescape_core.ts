export interface EntityDecoderPort {
  decode(entity: string): string;
}

const entityPattern = /(?<!\\)&(#(?:x[0-9a-fA-F]+|[0-9]+)|[a-zA-Z][a-zA-Z0-9]+);/g;

function decodeRange(source: string, decoder: EntityDecoderPort, preserveAngles: boolean): string {
  let output = '';
  let cursor = 0;
  for (const match of source.matchAll(entityPattern)) {
    const entity = match[0];
    const start = match.index;
    output += source.slice(cursor, start);
    let decoded = decoder.decode(entity);
    const before = output.at(-1);
    const after = source[start + entity.length];
    if ((preserveAngles && (decoded === '<' || decoded === '>')) ||
        (decoded === '*' && (before === '/' || after === '/')) ||
        (decoded === '/' && (before === '*' || after === '*'))) decoded = entity;
    output += decoded;
    cursor = start + entity.length;
  }
  return output + source.slice(cursor);
}

// Keep escaped angle brackets for C++ templates: Doxygen treats a decoded <I>
// as an italic HTML tag and can italicize the rest of the comment block.
export function decodeEntities(source: string, decoder: EntityDecoderPort): string {
  return decodeRange(source, decoder, true);
}

function codeCommand(line: string, command: 'code' | 'endcode'): boolean {
  let index = 0;
  while (line[index] === ' ' || line[index] === '\t') index++;
  if (line.startsWith('///', index)) index += 3;
  else if (line[index] === '*') index++;
  else return false;
  while (line[index] === ' ' || line[index] === '\t') index++;
  if (line[index] !== '@' && line[index] !== '\\') return false;
  index++;
  if (!line.startsWith(command, index)) return false;
  index += command.length;
  if (command === 'endcode') {
    const next = line[index] ?? '';
    return !((next >= 'a' && next <= 'z') || (next >= 'A' && next <= 'Z') ||
      (next >= '0' && next <= '9') || next === '_');
  }
  if (line[index] === '{') {
    const end = line.indexOf('}', index + 1);
    if (end < 0) return false;
    index = end + 1;
  }
  while (line[index] === ' ' || line[index] === '\t') index++;
  return index === line.length || line.slice(index) === '\n' || line.slice(index) === '\r\n';
}

export function decodeCodeBlocks(source: string, decoder: EntityDecoderPort): string {
  let output = '';
  let cursor = 0;
  let bodyStart = -1;
  for (let lineStart = 0; lineStart < source.length;) {
    const newline = source.indexOf('\n', lineStart);
    const lineEnd = newline < 0 ? source.length : newline + 1;
    const line = source.slice(lineStart, lineEnd);
    if (bodyStart < 0 && codeCommand(line, 'code')) {
      bodyStart = lineEnd;
    } else if (bodyStart >= 0 && codeCommand(line, 'endcode')) {
      output += source.slice(cursor, bodyStart);
      output += decodeRange(source.slice(bodyStart, lineStart), decoder, false);
      output += line;
      cursor = lineEnd;
      bodyStart = -1;
    }
    lineStart = lineEnd;
  }
  return output + source.slice(cursor);
}
