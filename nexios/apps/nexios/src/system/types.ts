export type DeviceClass = 'phone' | 'tablet';
export type ThemeMode = 'dark' | 'light';
export type MaterialMode = 'glass' | 'solid' | 'translucent';
export type BootPhase = 'boot' | 'setup' | 'lock' | 'shell';
export type AppId =
  | 'settings'
  | 'personalization'
  | 'privacy'
  | 'files'
  | 'direct'
  | 'connect'
  | 'ai'
  | 'notes'
  | 'clock'
  | 'calculator'
  | 'gallery'
  | 'browser'
  | 'updater'
  | 'phone'
  | 'contacts';

export type PermissionKind =
  | 'camera'
  | 'microphone'
  | 'location'
  | 'notifications'
  | 'files'
  | 'contacts'
  | 'background';
export type ConnectivityKey =
  | 'wifi'
  | 'bluetooth'
  | 'airplane'
  | 'hotspot'
  | 'flashlight'
  | 'rotation'
  | 'darkMode'
  | 'powerSaver';

export interface NotificationItem {
  id: string;
  app: string;
  title: string;
  body: string;
  group: 'messages' | 'system' | 'media' | 'ai' | 'connect';
  sensitive?: boolean;
  time: string;
  actions?: string[];
}

export interface DynamicActivity {
  kind: 'media' | 'timer' | 'transfer' | 'ai' | 'call' | 'connect' | 'idle';
  title: string;
  detail: string;
  progress: number;
  running: boolean;
}

export interface FileEntry {
  id: string;
  name: string;
  kind: 'folder' | 'document' | 'image' | 'audio' | 'video' | 'archive';
  size: string;
  modified: string;
  content?: string;
}

export interface DirectMessage {
  id: string;
  threadId: string;
  author: 'me' | 'peer';
  text: string;
  sentAt: string;
  state: 'local-only' | 'queued' | 'read-local';
}

export interface DirectThread {
  id: string;
  name: string;
  preview: string;
  transport: 'local-development';
}

export interface ConnectDevice {
  id: string;
  name: string;
  platform: 'NexiloopOS' | 'NexiOS' | 'Browser companion';
  paired: boolean;
  connected: boolean;
  trusted: boolean;
  capabilities: string[];
}

export interface AiMessage {
  id: string;
  role: 'user' | 'assistant' | 'system';
  text: string;
  createdAt: string;
}

export interface AiProviderInfo {
  id: string;
  label: string;
  mode: 'deterministic-test-double' | 'remote-configured' | 'local-model';
  network: boolean;
  configured: boolean;
  disclosure: string;
}

export interface Note {
  id: string;
  title: string;
  body: string;
  updatedAt: string;
}

export interface NexiPreferences {
  theme: ThemeMode;
  accent: string;
  wallpaper: 'aurora' | 'graphite' | 'dune' | 'meadow';
  material: MaterialMode;
  iconStyle: 'mono' | 'prism' | 'dot';
  fontScale: number;
  displayScale: number;
  animationIntensity: number;
  reducedMotion: boolean;
  reducedTransparency: boolean;
  sensitiveNotificationsHidden: boolean;
  diagnosticsEnabled: boolean;
  homeColumns: number;
  quickTileOrder: ConnectivityKey[];
}

export interface NexiState {
  phase: BootPhase;
  setupStep: number;
  deviceName: string;
  deviceClass: DeviceClass;
  unlockedAt?: string;
  pinEnabled: boolean;
  pin: string;
  activeApp?: AppId;
  splitApp?: AppId;
  appDrawerOpen: boolean;
  notificationShadeOpen: boolean;
  controlCenterOpen: boolean;
  dynamicExpanded: boolean;
  connectivity: Record<ConnectivityKey, boolean>;
  brightness: number;
  volume: number;
  permissions: Record<AppId, Partial<Record<PermissionKind, boolean>>>;
  notifications: NotificationItem[];
  dynamic: DynamicActivity;
  files: FileEntry[];
  threads: DirectThread[];
  messages: DirectMessage[];
  connectDevices: ConnectDevice[];
  connectScanning: boolean;
  clipboardSyncEnabled: boolean;
  notificationRelayEnabled: boolean;
  aiProviderId: string;
  aiNetworkProcessing: boolean;
  aiRetainHistory: boolean;
  aiMessages: AiMessage[];
  aiTaskRunning: boolean;
  notes: Note[];
  timerSeconds: number;
  stopwatchSeconds: number;
  mediaPlaying: boolean;
  setupComplete: boolean;
  preferences: NexiPreferences;
}

export interface AppDefinition {
  id: AppId;
  name: string;
  glyph: string;
  summary: string;
  permissions: PermissionKind[];
}
