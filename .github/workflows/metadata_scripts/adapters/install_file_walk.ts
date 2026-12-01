import { readFileSync, readdirSync } from 'node:fs';
import { join, relative, sep } from 'node:path';
import ignore, { type Ignore } from 'ignore';

type IgnoreScope = { directory: string; matcher: Ignore };

function localIgnore(directory: string): IgnoreScope | undefined {
  try {
    const rules = readFileSync(join(directory, '.gitignore'), 'utf8');
    return rules ? { directory, matcher: ignore().add(rules) } : undefined;
  } catch (error) {
    if ((error as NodeJS.ErrnoException).code === 'ENOENT') return undefined;
    throw error;
  }
}

function allowed(path: string, isDirectory: boolean, scopes: IgnoreScope[]): boolean {
  let ignored = false;
  for (const scope of scopes) {
    const relativePath = relative(scope.directory, path).split(sep).join('/') + (isDirectory ? '/' : '');
    const result = scope.matcher.test(relativePath);
    if (result.ignored) ignored = true;
    else if (result.unignored) ignored = false;
  }
  return !ignored;
}

/** List visible source files below the repository's include directory. */
export function currentInstallFiles(root: string): string[] {
  const files: string[] = [];
  const parent = localIgnore(root);
  const inherited = parent ? [parent] : [];
  const include = join(root, 'include');
  if (!allowed(include, true, inherited)) return files;

  const walk = (directory: string, inheritedScopes: IgnoreScope[]) => {
    const local = localIgnore(directory);
    const scopes = local ? [...inheritedScopes, local] : inheritedScopes;
    for (const entry of readdirSync(directory, { withFileTypes: true })) {
      const path = join(directory, entry.name);
      const isDirectory = entry.isDirectory();
      if (!allowed(path, isDirectory, scopes)) continue;
      if (isDirectory) walk(path, scopes);
      else if (entry.isFile()) files.push(relative(root, path).split(sep).join('/'));
    }
  };
  walk(include, inherited);
  return files.sort();
}
