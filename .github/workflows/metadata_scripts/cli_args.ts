import { resolve } from 'node:path';

export function rootArgument(args: readonly string[], defaultRoot: string): string {
  const index = args.indexOf('--root');
  if (index < 0) return resolve(defaultRoot);
  const value = args[index + 1];
  if (!value || value.startsWith('--')) throw new Error('--root requires a path');
  return resolve(value);
}
