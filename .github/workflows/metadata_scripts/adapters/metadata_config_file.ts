import { readFileSync } from 'node:fs';
import { validateMetadataConfig, type MetadataConfig } from '../metadata_config.ts';

export function loadMetadataConfig(): MetadataConfig {
  return validateMetadataConfig(JSON.parse(
    readFileSync(new URL('../metadata.config.json', import.meta.url), 'utf8'),
  ));
}
