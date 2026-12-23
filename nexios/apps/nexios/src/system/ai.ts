import type { AiProviderInfo } from './types';

export const AI_PROVIDERS: AiProviderInfo[] = [
  {
    id: 'deterministic-local',
    label: 'On-device deterministic test double',
    mode: 'deterministic-test-double',
    network: false,
    configured: true,
    disclosure:
      'No machine-learning model is running. Responses are deterministic transformations for architecture and UI verification only.',
  },
  {
    id: 'remote-openai-compatible',
    label: 'Remote OpenAI-compatible endpoint',
    mode: 'remote-configured',
    network: true,
    configured: false,
    disclosure:
      'Requires a user-provided endpoint and credential stored in platform secure storage. Not configured in this prototype.',
  },
  {
    id: 'local-model-runtime',
    label: 'Local model runtime',
    mode: 'local-model',
    network: false,
    configured: false,
    disclosure:
      'Requires a licensed model runtime and device-specific acceleration. Not configured in this prototype.',
  },
];

const SMALL_TRANSLATIONS: Record<string, string> = {
  hello: 'hola',
  privacy: 'privacidad',
  welcome: 'bienvenido',
  settings: 'configuración',
  connect: 'conectar',
};

function words(text: string): string[] {
  return text.trim().split(/\s+/).filter(Boolean);
}

export function deterministicAssistant(prompt: string): string {
  const clean = prompt.trim();
  if (!clean)
    return 'Ask for a summary, rewrite, translation, or contextual help. This test provider does not infer intent beyond those commands.';
  const lower = clean.toLowerCase();

  if (lower.startsWith('summarise ') || lower.startsWith('summarize ')) {
    const source = clean.replace(/^summari[sz]e\s+/i, '');
    const sentences = source.split(/(?<=[.!?])\s+/).filter(Boolean);
    const selected = sentences.slice(0, Math.min(2, sentences.length)).join(' ');
    const count = words(source).length;
    return `Summary (${count} words observed): ${selected || source.slice(0, 160)}${source.length > 160 && !selected ? '…' : ''}`;
  }

  if (lower.startsWith('rewrite ') || lower.startsWith('improve ')) {
    const source = clean.replace(/^(rewrite|improve)\s+/i, '');
    const polished = source.charAt(0).toUpperCase() + source.slice(1).replace(/\s+/g, ' ').trim();
    return `Rewritten: ${polished}${/[.!?]$/.test(polished) ? '' : '.'}`;
  }

  if (lower.startsWith('translate ')) {
    const source = clean.replace(/^translate\s+/i, '');
    const translated = words(source)
      .map((word) => SMALL_TRANSLATIONS[word.toLowerCase().replace(/[^a-z]/g, '')] ?? word)
      .join(' ');
    return `Deterministic Spanish-word sample translation: ${translated}. This is a test transformation, not a production translation model.`;
  }

  if (lower.includes('privacy') || lower.includes('permission')) {
    return 'NexiOS privacy guidance: review permission scope before enabling a feature, prefer on-device processing, keep network processing off unless needed, and revoke paired devices you no longer use.';
  }

  if (lower.includes('connect') || lower.includes('direct')) {
    return 'Nexiloop Connect is implemented here as a local development transport boundary. Pairing, revocation and capability negotiation have UI and tests, but no LAN transport or production backend is configured.';
  }

  return `I can help with summaries, rewrites, small deterministic translation samples, privacy settings and Nexiloop integration boundaries. Your prompt stayed in this local test provider; no remote model was called.`;
}

export async function runCancellableAiTask(
  prompt: string,
  signal: AbortSignal,
  latencyMs = 250,
): Promise<string> {
  return new Promise((resolve, reject) => {
    const timer = setTimeout(() => {
      if (signal.aborted) reject(new DOMException('AI task cancelled', 'AbortError'));
      else resolve(deterministicAssistant(prompt));
    }, latencyMs);
    const abort = () => {
      clearTimeout(timer);
      reject(new DOMException('AI task cancelled', 'AbortError'));
    };
    if (typeof signal.addEventListener === 'function')
      signal.addEventListener('abort', abort, { once: true });
    else signal.onabort = abort;
  });
}
