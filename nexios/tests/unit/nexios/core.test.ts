import { describe, expect, it } from 'vitest';
import { deterministicAssistant, runCancellableAiTask } from '../../../apps/nexios/src/system/ai';
import {
  canPairDevice,
  pairDevice,
  pairingCodeHash,
  revokeDevice,
  validateConnectMessage,
} from '../../../apps/nexios/src/system/connect';
import { INITIAL_DEVICES } from '../../../apps/nexios/src/system/data';
import {
  createLocalMessage,
  messageTransportDisclosure,
  searchMessages,
  threadPreview,
} from '../../../apps/nexios/src/system/direct';

describe('Nexi AI deterministic provider', () => {
  it('summarises explicit content without network access', () => {
    const answer = deterministicAssistant(
      'summarise NexiOS protects privacy. It uses explicit permissions. It labels incomplete services.',
    );
    expect(answer).toContain('Summary');
    expect(answer).toContain('NexiOS protects privacy');
  });

  it('discloses limited translation capability', () => {
    expect(deterministicAssistant('translate hello privacy')).toContain('not a production translation model');
  });

  it('supports cancellation', async () => {
    const controller = new AbortController();
    const task = runCancellableAiTask('summarise hello.', controller.signal, 20);
    controller.abort();
    await expect(task).rejects.toMatchObject({ name: 'AbortError' });
  });
});

describe('Nexiloop Connect protocol boundary', () => {
  it('validates and clips well-formed messages', () => {
    expect(validateConnectMessage({ type: 'clipboard', deviceId: 'loop-dev', text: 'hello' })).toEqual({
      type: 'clipboard',
      deviceId: 'loop-dev',
      text: 'hello',
    });
  });

  it('rejects malformed device identifiers', () => {
    expect(validateConnectMessage({ type: 'revoke', deviceId: '../bad' })).toBeNull();
  });

  it('requires a matching explicit pairing code', () => {
    const device = INITIAL_DEVICES[0]!;
    expect(canPairDevice(device, '123456', '123456')).toBe(true);
    expect(canPairDevice(device, '123456', '654321')).toBe(false);
    expect(pairingCodeHash('123456')).not.toBe('123456');
  });

  it('pairing and revocation transition trust state', () => {
    const device = INITIAL_DEVICES[0]!;
    const paired = pairDevice(device);
    expect(paired.trusted).toBe(true);
    expect(revokeDevice(paired).trusted).toBe(false);
  });
});

describe('Nexiloop Direct local transport', () => {
  it('creates local-only messages and rejects empty payloads', () => {
    expect(createLocalMessage('ari', 'hello', new Date(1000))?.state).toBe('local-only');
    expect(createLocalMessage('ari', '   ', new Date(1000))).toBeNull();
  });

  it('searches and previews thread history', () => {
    const message = createLocalMessage('ari', 'Transport test is ready', new Date(1000))!;
    expect(searchMessages([message], 'transport')).toHaveLength(1);
    expect(threadPreview([message], 'ari')).toBe('Transport test is ready');
  });

  it('never implies backend delivery for local messages', () => {
    expect(messageTransportDisclosure('local-only')).toContain('no backend transport');
  });
});
