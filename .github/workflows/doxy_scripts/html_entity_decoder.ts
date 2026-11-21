import { decodeEntity } from 'html-entities';
import type { EntityDecoderPort } from './entity_unescape_core.ts';

/** Adapt the HTML5 entity library to the Doxygen source transformation. */
export const htmlEntityDecoder: EntityDecoderPort = {
  decode(entity) { return decodeEntity(entity, { level: 'html5' }); },
};
