import type { ConnectDevice } from './types';

export type ConnectMessage =
  | { type: 'hello'; deviceId: string; nonce: string; capabilities: string[] }
  | { type: 'pair-request'; deviceId: string; pairingCodeHash: string }
  | { type: 'pair-accept'; deviceId: string; sessionNonce: string }
  | { type: 'clipboard'; deviceId: string; text: string }
  | { type: 'file-offer'; deviceId: string; name: string; size: number }
  | { type: 'revoke'; deviceId: string };

export function pairingCodeHash(code: string): string {
  let hash = 2166136261;
  for (const char of code.normalize('NFKC')) {
    hash ^= char.codePointAt(0) ?? 0;
    hash = Math.imul(hash, 16777619);
  }
  return `fnv1a-${(hash >>> 0).toString(16).padStart(8, '0')}`;
}

export function canPairDevice(device: ConnectDevice, code: string, expectedCode: string): boolean {
  return (
    !device.trusted && code.trim().length >= 6 && pairingCodeHash(code) === pairingCodeHash(expectedCode)
  );
}

export function pairDevice(device: ConnectDevice): ConnectDevice {
  return { ...device, paired: true, connected: true, trusted: true };
}

export function revokeDevice(device: ConnectDevice): ConnectDevice {
  return { ...device, paired: false, connected: false, trusted: false };
}

export function validateConnectMessage(value: unknown): ConnectMessage | null {
  if (!value || typeof value !== 'object') return null;
  const message = value as Record<string, unknown>;
  const deviceId =
    typeof message.deviceId === 'string' && /^[A-Za-z0-9_-]{1,64}$/.test(message.deviceId)
      ? message.deviceId
      : null;
  if (!deviceId) return null;
  switch (message.type) {
    case 'hello':
      if (typeof message.nonce === 'string' && Array.isArray(message.capabilities)) {
        return {
          type: 'hello',
          deviceId,
          nonce: message.nonce.slice(0, 96),
          capabilities: message.capabilities.filter((c): c is string => typeof c === 'string').slice(0, 16),
        };
      }
      return null;
    case 'pair-request':
      return typeof message.pairingCodeHash === 'string'
        ? { type: 'pair-request', deviceId, pairingCodeHash: message.pairingCodeHash.slice(0, 128) }
        : null;
    case 'pair-accept':
      return typeof message.sessionNonce === 'string'
        ? { type: 'pair-accept', deviceId, sessionNonce: message.sessionNonce.slice(0, 96) }
        : null;
    case 'clipboard':
      return typeof message.text === 'string'
        ? { type: 'clipboard', deviceId, text: message.text.slice(0, 4000) }
        : null;
    case 'file-offer':
      return typeof message.name === 'string' && typeof message.size === 'number' && message.size >= 0
        ? { type: 'file-offer', deviceId, name: message.name.slice(0, 160), size: message.size }
        : null;
    case 'revoke':
      return { type: 'revoke', deviceId };
    default:
      return null;
  }
}
