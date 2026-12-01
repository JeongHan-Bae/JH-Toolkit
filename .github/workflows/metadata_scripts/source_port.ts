export type CMakeSourcePort = {
  read(file: string): string;
  exists(file: string): boolean;
  cachedFetchSource(name: string, root: string): string;
  temporaryDirectory(): string;
  clone(repository: string, ref: string, destination: string): void;
  removeDirectory(directory: string): void;
};
