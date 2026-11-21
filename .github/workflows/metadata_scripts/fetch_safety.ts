/** A FetchContent name must remain a single local directory component. */
export function safeFetchName(name: string): boolean {
  return name !== '.' && name !== '..' && /^[A-Za-z0-9_][A-Za-z0-9_.-]*$/.test(name);
}
