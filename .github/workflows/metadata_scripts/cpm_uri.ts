export interface CpmGithubUri {
  name: string;
  version: string;
  repository: string;
}

/** Parse CPM's gh:owner/repository@version#revision shortcut once. */
export function parseCpmGithubUri(uri: string | undefined): CpmGithubUri | undefined {
  if (!uri?.startsWith('gh:')) return undefined;
  const at = uri.indexOf('@', 3);
  if (at < 0) return undefined;
  const [owner, name, extra] = uri.slice(3, at).split('/');
  if (!owner || !name || extra || !/^[A-Za-z0-9_.-]+$/.test(owner) ||
      !/^[A-Za-z0-9_.-]+$/.test(name)) return undefined;
  const hash = uri.indexOf('#', at + 1);
  const version = uri.slice(at + 1, hash < 0 ? undefined : hash);
  if (!version) return undefined;
  return { name, version, repository: `https://github.com/${owner}/${name}` };
}
