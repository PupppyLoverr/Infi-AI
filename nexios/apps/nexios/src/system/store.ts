import { create } from 'zustand';
import { persist } from 'zustand/middleware';
import { runCancellableAiTask } from './ai';
import { canPairDevice, pairDevice, revokeDevice } from './connect';
import {
  DEFAULT_PREFERENCES,
  INITIAL_DEVICES,
  INITIAL_FILES,
  INITIAL_NOTIFICATIONS,
  INITIAL_THREADS,
} from './data';
import { threadPreview } from './direct';
import type { AppId, ConnectivityKey, NexiPreferences, NexiState, Note, PermissionKind } from './types';

type PreferencePatch = Partial<NexiPreferences>;

export interface NexiStore extends NexiState {
  bootComplete: () => void;
  advanceSetup: () => void;
  finishSetup: () => void;
  unlock: (pin?: string) => boolean;
  lock: () => void;
  resetPrototype: () => void;
  setDeviceName: (name: string) => void;
  setDeviceClass: (deviceClass: NexiState['deviceClass']) => void;
  openApp: (app: AppId) => void;
  openSplitApp: (app: AppId) => void;
  closeApps: () => void;
  setOverlay: (overlay: 'drawer' | 'shade' | 'control' | null) => void;
  setDynamicExpanded: (expanded: boolean) => void;
  toggleConnectivity: (key: ConnectivityKey) => void;
  setBrightness: (value: number) => void;
  setVolume: (value: number) => void;
  updatePreferences: (patch: PreferencePatch) => void;
  setPermission: (app: AppId, permission: PermissionKind, granted: boolean) => void;
  dismissNotification: (id: string) => void;
  runNotificationAction: (id: string, action: string) => void;
  setConnectScanning: (scanning: boolean) => void;
  pairConnectDevice: (id: string, pairingCode: string) => boolean;
  disconnectConnectDevice: (id: string) => void;
  revokeConnectDevice: (id: string) => void;
  setClipboardSync: (enabled: boolean) => void;
  setNotificationRelay: (enabled: boolean) => void;
  setAiProvider: (id: string) => void;
  setAiNetworkProcessing: (enabled: boolean) => void;
  setAiRetainHistory: (enabled: boolean) => void;
  askAi: (prompt: string) => Promise<void>;
  cancelAi: () => void;
  addNote: (title: string, body: string) => void;
  updateNote: (id: string, patch: Partial<Note>) => void;
  deleteNote: (id: string) => void;
  startTimer: (seconds: number) => void;
  pauseTimer: () => void;
  resetTimer: () => void;
  tickTimer: () => void;
  tickStopwatch: () => void;
  resetStopwatch: () => void;
  toggleMedia: () => void;
}

let aiController: AbortController | null = null;

const baseState = (): NexiState => ({
  phase: 'boot',
  setupStep: 0,
  deviceName: 'Nexi Phone',
  deviceClass: 'phone',
  pinEnabled: false,
  pin: '0000',
  activeApp: undefined,
  splitApp: undefined,
  appDrawerOpen: false,
  notificationShadeOpen: false,
  controlCenterOpen: false,
  dynamicExpanded: false,
  connectivity: {
    wifi: true,
    bluetooth: true,
    airplane: false,
    hotspot: false,
    flashlight: false,
    rotation: true,
    darkMode: true,
    powerSaver: false,
  },
  brightness: 72,
  volume: 44,
  permissions: {
    files: { files: true },
    direct: { notifications: true, contacts: false },
    connect: { notifications: true },
    ai: { microphone: false, files: false },
    gallery: { files: true, camera: false },
    phone: { contacts: false, microphone: false },
    contacts: { contacts: true },
    settings: {},
    personalization: {},
    privacy: {},
    notes: { files: true },
    clock: { notifications: true },
    calculator: {},
    browser: {},
    updater: {},
  },
  notifications: INITIAL_NOTIFICATIONS,
  dynamic: {
    kind: 'media',
    title: 'Glasshouse — Lights On',
    detail: 'Media session · local demo metadata',
    progress: 38,
    running: true,
  },
  files: INITIAL_FILES,
  threads: INITIAL_THREADS,
  messages: [
    {
      id: 'm-seed',
      threadId: 'ari',
      author: 'peer',
      text: 'Transport boundary is ready for integration testing.',
      sentAt: new Date().toISOString(),
      state: 'read-local',
    },
  ],
  connectDevices: INITIAL_DEVICES,
  connectScanning: false,
  clipboardSyncEnabled: false,
  notificationRelayEnabled: false,
  aiProviderId: 'deterministic-local',
  aiNetworkProcessing: false,
  aiRetainHistory: true,
  aiMessages: [
    {
      id: 'ai-welcome',
      role: 'assistant',
      text: 'Nexi AI is running the deterministic local test provider. Try “summarise …”, “rewrite …”, “translate hello privacy”, or ask about privacy.',
      createdAt: new Date().toISOString(),
    },
  ],
  aiTaskRunning: false,
  notes: [
    {
      id: 'note-1',
      title: 'NexiOS verification ideas',
      body: 'Exercise phone and tablet layouts, cancellation, persistence, permission revocation, and Direct local transport disclosure.',
      updatedAt: new Date().toISOString(),
    },
  ],
  timerSeconds: 0,
  stopwatchSeconds: 0,
  mediaPlaying: true,
  setupComplete: false,
  preferences: DEFAULT_PREFERENCES,
});

function withDynamicTransfer(state: NexiState, title: string, detail: string, progress: number): NexiState {
  return {
    ...state,
    dynamic: { kind: 'transfer', title, detail, progress, running: progress < 100 },
  };
}

export const useNexiStore = create<NexiStore>()(
  persist(
    (set, get) => ({
      ...baseState(),
      bootComplete: () => set((s) => ({ phase: s.setupComplete ? 'lock' : 'setup' })),
      advanceSetup: () => set((s) => ({ setupStep: Math.min(4, s.setupStep + 1) })),
      finishSetup: () => set({ setupComplete: true, phase: 'lock' }),
      unlock: (pin) => {
        const s = get();
        if (s.pinEnabled && pin !== s.pin) return false;
        set({ phase: 'shell', unlockedAt: new Date().toISOString() });
        return true;
      },
      lock: () =>
        set({
          phase: 'lock',
          activeApp: undefined,
          splitApp: undefined,
          appDrawerOpen: false,
          notificationShadeOpen: false,
          controlCenterOpen: false,
        }),
      resetPrototype: () => {
        aiController?.abort();
        set({ ...baseState(), phase: 'boot' });
      },
      setDeviceName: (deviceName) => set({ deviceName: deviceName.trim().slice(0, 40) || 'Nexi Phone' }),
      setDeviceClass: (deviceClass) => set({ deviceClass }),
      openApp: (activeApp) =>
        set({
          activeApp,
          splitApp: undefined,
          appDrawerOpen: false,
          notificationShadeOpen: false,
          controlCenterOpen: false,
        }),
      openSplitApp: (splitApp) =>
        set((s) =>
          s.deviceClass === 'tablet' && s.activeApp && s.activeApp !== splitApp
            ? { splitApp }
            : { activeApp: splitApp, splitApp: undefined },
        ),
      closeApps: () => set({ activeApp: undefined, splitApp: undefined }),
      setOverlay: (overlay) =>
        set({
          appDrawerOpen: overlay === 'drawer',
          notificationShadeOpen: overlay === 'shade',
          controlCenterOpen: overlay === 'control',
        }),
      setDynamicExpanded: (dynamicExpanded) => set({ dynamicExpanded }),
      toggleConnectivity: (key) =>
        set((s) => {
          const next = { ...s.connectivity, [key]: !s.connectivity[key] };
          if (key === 'airplane' && next.airplane) {
            next.wifi = false;
            next.bluetooth = false;
            next.hotspot = false;
          }
          return { connectivity: next };
        }),
      setBrightness: (brightness) => set({ brightness: Math.max(0, Math.min(100, brightness)) }),
      setVolume: (volume) => set({ volume: Math.max(0, Math.min(100, volume)) }),
      updatePreferences: (patch) =>
        set((s) => ({
          preferences: { ...s.preferences, ...patch },
          connectivity:
            typeof patch.theme === 'undefined'
              ? s.connectivity
              : { ...s.connectivity, darkMode: patch.theme === 'dark' },
        })),
      setPermission: (app, permission, granted) =>
        set((s) => ({
          permissions: {
            ...s.permissions,
            [app]: { ...s.permissions[app], [permission]: granted },
          },
        })),
      dismissNotification: (id) =>
        set((s) => ({ notifications: s.notifications.filter((n) => n.id !== id) })),
      runNotificationAction: (id, action) => {
        const n = get().notifications.find((item) => item.id === id);
        if (!n) return;
        if (action === 'Open Connect') get().openApp('connect');
        if (action === 'Review AI data') get().openApp('ai');
        if (action === 'Pause' || action === 'Resume') get().toggleMedia();
        if (action === 'Reply' || action === 'Mark read') get().openApp('direct');
        if (action === 'Dismiss') get().dismissNotification(id);
      },
      setConnectScanning: (connectScanning) => set({ connectScanning }),
      pairConnectDevice: (id, pairingCode) => {
        const device = get().connectDevices.find((item) => item.id === id);
        if (!device || !canPairDevice(device, pairingCode, '246810')) return false;
        set((s) => ({
          connectDevices: s.connectDevices.map((item) => (item.id === id ? pairDevice(item) : item)),
          connectScanning: false,
          dynamic: {
            kind: 'connect',
            title: 'Nexiloop Connect paired',
            detail: 'Local development transport boundary only',
            progress: 100,
            running: false,
          },
        }));
        return true;
      },
      disconnectConnectDevice: (id) =>
        set((s) => ({
          connectDevices: s.connectDevices.map((device) =>
            device.id === id ? { ...device, connected: false } : device,
          ),
        })),
      revokeConnectDevice: (id) =>
        set((s) => ({
          connectDevices: s.connectDevices.map((device) =>
            device.id === id ? revokeDevice(device) : device,
          ),
        })),
      setClipboardSync: (clipboardSyncEnabled) => set({ clipboardSyncEnabled }),
      setNotificationRelay: (notificationRelayEnabled) => set({ notificationRelayEnabled }),
      setAiProvider: (aiProviderId) => set({ aiProviderId }),
      setAiNetworkProcessing: (aiNetworkProcessing) => set({ aiNetworkProcessing }),
      setAiRetainHistory: (aiRetainHistory) => set({ aiRetainHistory }),
      askAi: async (prompt) => {
        const clean = prompt.trim();
        if (!clean || get().aiTaskRunning) return;
        aiController?.abort();
        aiController = new AbortController();
        const userMessage = {
          id: `u-${Date.now()}`,
          role: 'user' as const,
          text: clean,
          createdAt: new Date().toISOString(),
        };
        set((s) => ({
          aiMessages: [...s.aiMessages, userMessage],
          aiTaskRunning: true,
          dynamic: {
            kind: 'ai',
            title: 'Nexi AI working',
            detail: clean.slice(0, 56),
            progress: 54,
            running: true,
          },
        }));
        try {
          const answer = await runCancellableAiTask(clean, aiController.signal, 550);
          set((s) => ({
            aiMessages: s.aiRetainHistory
              ? [
                  ...s.aiMessages,
                  {
                    id: `a-${Date.now()}`,
                    role: 'assistant' as const,
                    text: answer,
                    createdAt: new Date().toISOString(),
                  },
                ]
              : [
                  ...s.aiMessages.filter((m) => m.id !== userMessage.id),
                  {
                    id: `a-${Date.now()}`,
                    role: 'assistant' as const,
                    text: `${answer}\n\nHistory retention is off; this exchange is not persisted.`,
                    createdAt: new Date().toISOString(),
                  },
                ],
            aiTaskRunning: false,
            dynamic: {
              kind: 'ai',
              title: 'Nexi AI finished',
              detail: 'Deterministic local test provider',
              progress: 100,
              running: false,
            },
          }));
        } catch {
          set({
            aiTaskRunning: false,
            dynamic: {
              kind: 'ai',
              title: 'Nexi AI cancelled',
              detail: 'Task stopped by user',
              progress: 0,
              running: false,
            },
          });
        }
      },
      cancelAi: () => aiController?.abort(),
      addNote: (title, body) => {
        const trimmed = title.trim();
        if (!trimmed) return;
        set((s) => ({
          notes: [
            {
              id: `note-${Date.now()}`,
              title: trimmed.slice(0, 80),
              body: body.slice(0, 4000),
              updatedAt: new Date().toISOString(),
            },
            ...s.notes,
          ],
        }));
      },
      updateNote: (id, patch) =>
        set((s) => ({
          notes: s.notes.map((note) =>
            note.id === id ? { ...note, ...patch, updatedAt: new Date().toISOString() } : note,
          ),
        })),
      deleteNote: (id) => set((s) => ({ notes: s.notes.filter((note) => note.id !== id) })),
      startTimer: (seconds) =>
        set({
          timerSeconds: Math.max(0, Math.min(36000, Math.floor(seconds))),
          dynamic: {
            kind: 'timer',
            title: 'Timer running',
            detail: `${Math.floor(seconds / 60)} minutes`,
            progress: 0,
            running: true,
          },
        }),
      pauseTimer: () => set((s) => ({ dynamic: { ...s.dynamic, running: false, title: 'Timer paused' } })),
      resetTimer: () =>
        set({
          timerSeconds: 0,
          dynamic: {
            kind: 'idle',
            title: 'Nexi Dynamic',
            detail: 'No live activity',
            progress: 0,
            running: false,
          },
        }),
      tickTimer: () =>
        set((s) => {
          if (!s.dynamic.running || s.dynamic.kind !== 'timer' || s.timerSeconds <= 0) return {};
          const timerSeconds = s.timerSeconds - 1;
          return {
            timerSeconds,
            dynamic: {
              ...s.dynamic,
              detail:
                timerSeconds > 0
                  ? `${Math.floor(timerSeconds / 60)}:${String(timerSeconds % 60).padStart(2, '0')} remaining`
                  : 'Timer finished',
              progress: timerSeconds > 0 ? s.dynamic.progress : 100,
              running: timerSeconds > 0,
              title: timerSeconds > 0 ? 'Timer running' : 'Timer finished',
            },
          };
        }),
      tickStopwatch: () => set((s) => ({ stopwatchSeconds: s.stopwatchSeconds + 1 })),
      resetStopwatch: () => set({ stopwatchSeconds: 0 }),
      toggleMedia: () =>
        set((s) => ({
          mediaPlaying: !s.mediaPlaying,
          dynamic: {
            ...s.dynamic,
            kind: 'media',
            title: 'Glasshouse — Lights On',
            detail: !s.mediaPlaying ? 'Playing · local demo metadata' : 'Paused · local demo metadata',
            running: !s.mediaPlaying,
          },
        })),
    }),
    {
      name: 'nexios-state-v1',
      partialize: (s) => ({
        setupStep: s.setupStep,
        deviceName: s.deviceName,
        deviceClass: s.deviceClass,
        pinEnabled: s.pinEnabled,
        pin: s.pin,
        setupComplete: s.setupComplete,
        connectivity: s.connectivity,
        brightness: s.brightness,
        volume: s.volume,
        permissions: s.permissions,
        files: s.files,
        threads: s.threads.map((thread) => ({ ...thread, preview: threadPreview(s.messages, thread.id) })),
        messages: s.messages,
        connectDevices: s.connectDevices,
        clipboardSyncEnabled: s.clipboardSyncEnabled,
        notificationRelayEnabled: s.notificationRelayEnabled,
        aiProviderId: s.aiProviderId,
        aiNetworkProcessing: s.aiNetworkProcessing,
        aiRetainHistory: s.aiRetainHistory,
        aiMessages: s.aiRetainHistory ? s.aiMessages : s.aiMessages.slice(0, 1),
        notes: s.notes,
        preferences: s.preferences,
      }),
      merge: (persisted, current) => ({ ...current, ...(persisted as object), phase: 'boot' }) as NexiStore,
    },
  ),
);

export function useEffectiveMotion(): number {
  return useNexiStore((s) => (s.preferences.reducedMotion ? 0 : s.preferences.animationIntensity));
}

export { withDynamicTransfer };
