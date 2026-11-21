export function trailingComment(source: string, endIndex: number): string | undefined {
  const lineEnd = source.indexOf('\n', endIndex);
  const tail = source.slice(endIndex, lineEnd < 0 ? source.length : lineEnd).trimStart();
  if (tail.startsWith('//')) return tail.slice(2).trim();
  if (tail.startsWith('/*')) {
    const end = tail.indexOf('*/', 2);
    if (end >= 0) return tail.slice(2, end).trim();
  }
  return undefined;
}
