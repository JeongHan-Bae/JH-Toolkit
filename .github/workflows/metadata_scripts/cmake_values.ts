function validVariableName(name: string): boolean {
  if (!name) return false;
  for (let index = 0; index < name.length; index++) {
    const char = name[index]!;
    const letter = (char >= 'A' && char <= 'Z') || (char >= 'a' && char <= 'z');
    if (!letter && char !== '_' && !(index > 0 && char >= '0' && char <= '9')) return false;
  }
  return true;
}

function substituteOnce(source: string, variables: ReadonlyMap<string, string>): string {
  let output = '';
  let cursor = 0;
  let search = 0;
  while (true) {
    const start = source.indexOf('${', search);
    if (start < 0) break;
    const end = source.indexOf('}', start + 2);
    if (end < 0) break;
    const name = source.slice(start + 2, end);
    if (!validVariableName(name)) {
      search = start + 2;
      continue;
    }
    output += source.slice(cursor, start);
    output += variables.get(name) ?? source.slice(start, end + 1);
    cursor = end + 1;
    search = cursor;
  }
  return output + source.slice(cursor);
}

/** Expand the bounded CMake variable forms supported by metadata analysis. */
export function expandCMakeVariables(source: string, variables: ReadonlyMap<string, string>): string {
  let output = source;
  for (let pass = 0; pass < 4; pass++) {
    const next = substituteOnce(output, variables);
    if (next === output) break;
    output = next;
  }
  return output;
}

const interfacePrefixes = ['$<BUILD_INTERFACE:', '$<INSTALL_INTERFACE:', '$<LINK_ONLY:'];

/** Keep only concrete link names after one supported outer interface wrapper. */
export function linkTargets(source: string): string[] {
  let value = source;
  for (const prefix of interfacePrefixes) {
    if (value.startsWith(prefix) && value.endsWith('>') && value.length > prefix.length + 1) {
      value = value.slice(prefix.length, -1);
      break;
    }
  }
  const first = value[0] ?? '';
  if (value.includes('$<') || value.includes('${') || first === '$' || first === '-' ||
      first === '/' || first === '.' || (first >= '0' && first <= '9') || value.startsWith('::')) return [];
  return value.split(';').filter(item => item && item !== 'NOTFOUND');
}
