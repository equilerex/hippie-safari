// Where every button and easter egg is in its clips, kept in this browser per event.
// The firmware makes and reads the values, see PlaybackControllerImpl::savePosition().
import { readObject, writeObject } from './storage.js?v=8301ecf3';

const keyOf = (event) => `hippie.positions.${event}`;

export const readPositions = (event, storage) => readObject(keyOf(event), storage);

export const savePosition = (event, key, value, storage) =>
  writeObject(keyOf(event), { ...readPositions(event, storage), [key]: value }, storage);
