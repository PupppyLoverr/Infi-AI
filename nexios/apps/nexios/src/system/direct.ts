import type { DirectMessage } from './types';

export function createLocalMessage(threadId: string, text: string, now = new Date()): DirectMessage | null {
  const trimmed = text.trim();
  if (!trimmed || trimmed.length > 4000 || !/^[A-Za-z0-9_-]{1,64}$/.test(threadId)) return null;
  return {
    id: `m-${now.getTime()}-${Math.random().toString(16).slice(2, 8)}`,
    threadId,
    author: 'me',
    text: trimmed,
    sentAt: now.toISOString(),
    state: 'local-only',
  };
}

export function searchMessages(messages: DirectMessage[], query: string): DirectMessage[] {
  const q = query.trim().toLowerCase();
  if (!q) return messages;
  return messages.filter((message) => message.text.toLowerCase().includes(q));
}

export function threadPreview(messages: DirectMessage[], threadId: string): string {
  const latest = [...messages].reverse().find((message) => message.threadId === threadId);
  return latest?.text ?? 'No messages yet';
}

export function messageTransportDisclosure(state: DirectMessage['state']): string {
  switch (state) {
    case 'local-only':
      return 'Stored locally only; no backend transport is configured.';
    case 'queued':
      return 'Queued for a configured transport.';
    case 'read-local':
      return 'Read in this local development build.';
  }
}
