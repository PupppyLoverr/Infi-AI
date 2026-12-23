import type {
  AppDefinition,
  ConnectDevice,
  DirectThread,
  FileEntry,
  NexiPreferences,
  NotificationItem,
  PermissionKind,
} from './types';

export const APP_DEFINITIONS: AppDefinition[] = [
  {
    id: 'settings',
    name: 'Settings',
    glyph: '⚙',
    summary: 'System, display, network, battery and accessibility controls',
    permissions: [],
  },
  {
    id: 'personalization',
    name: 'Personalise',
    glyph: '◐',
    summary: 'Wallpaper, dynamic colour, icons, motion and home layout',
    permissions: [],
  },
  {
    id: 'privacy',
    name: 'Privacy',
    glyph: '◉',
    summary: 'Permissions, AI data controls, indicators and device access',
    permissions: [],
  },
  {
    id: 'files',
    name: 'Files',
    glyph: '▣',
    summary: 'Local document browser with safe storage boundaries',
    permissions: ['files'],
  },
  {
    id: 'direct',
    name: 'Direct',
    glyph: '◈',
    summary: 'Nexiloop Direct conversations on a documented local transport',
    permissions: ['notifications', 'contacts'],
  },
  {
    id: 'connect',
    name: 'Connect',
    glyph: '⌁',
    summary: 'Pair and manage Nexiloop ecosystem devices',
    permissions: ['notifications'],
  },
  {
    id: 'ai',
    name: 'Nexi AI',
    glyph: '✦',
    summary: 'Transparent assistant with configurable providers and cancellation',
    permissions: ['microphone', 'files'],
  },
  {
    id: 'notes',
    name: 'Notes',
    glyph: '✎',
    summary: 'Fast local notes with persistent storage',
    permissions: ['files'],
  },
  {
    id: 'clock',
    name: 'Clock',
    glyph: '◷',
    summary: 'Clock, timer and stopwatch feeding Nexi Dynamic',
    permissions: ['notifications'],
  },
  {
    id: 'calculator',
    name: 'Calculator',
    glyph: '∑',
    summary: 'A precise system calculator',
    permissions: [],
  },
  {
    id: 'gallery',
    name: 'Gallery',
    glyph: '▧',
    summary: 'Media browser for local images and generated placeholders',
    permissions: ['files', 'camera'],
  },
  {
    id: 'browser',
    name: 'Browser',
    glyph: '◎',
    summary: 'Web shell integration boundary and reader surface',
    permissions: [],
  },
  {
    id: 'updater',
    name: 'Updater',
    glyph: '↻',
    summary: 'Update channel, recovery state and verified-build status',
    permissions: [],
  },
  {
    id: 'phone',
    name: 'Phone',
    glyph: '☏',
    summary: 'Telephony integration boundary and emergency-call state',
    permissions: ['contacts', 'microphone'],
  },
  {
    id: 'contacts',
    name: 'Contacts',
    glyph: '◍',
    summary: 'Local contacts scoped by permission',
    permissions: ['contacts'],
  },
];

export const DEFAULT_PREFERENCES: NexiPreferences = {
  theme: 'dark',
  accent: '#0A84FF',
  wallpaper: 'aurora',
  material: 'glass',
  iconStyle: 'prism',
  fontScale: 1,
  displayScale: 1,
  animationIntensity: 1,
  reducedMotion: false,
  reducedTransparency: false,
  sensitiveNotificationsHidden: true,
  diagnosticsEnabled: false,
  homeColumns: 4,
  quickTileOrder: [
    'wifi',
    'bluetooth',
    'airplane',
    'flashlight',
    'rotation',
    'darkMode',
    'powerSaver',
    'hotspot',
  ],
};

export const INITIAL_NOTIFICATIONS: NotificationItem[] = [
  {
    id: 'n-connect',
    app: 'Nexiloop Connect',
    title: 'Connect is ready',
    body: 'Pairing is off until you explicitly start discovery.',
    group: 'connect',
    time: '09:41',
    actions: ['Open Connect', 'Dismiss'],
  },
  {
    id: 'n-ai',
    app: 'Nexi AI',
    title: 'Private by default',
    body: 'The configured provider is a deterministic test double. No prompt leaves this device.',
    group: 'ai',
    time: '09:42',
    actions: ['Review AI data'],
  },
  {
    id: 'n-message',
    app: 'Nexiloop Direct',
    title: 'Ari — local development thread',
    body: 'Transport boundary is ready for integration testing.',
    group: 'messages',
    sensitive: true,
    time: '09:44',
    actions: ['Reply', 'Mark read'],
  },
  {
    id: 'n-media',
    app: 'Music',
    title: 'Glasshouse — Lights On',
    body: 'Media session active in Nexi Dynamic.',
    group: 'media',
    time: '09:45',
    actions: ['Pause', 'Next'],
  },
];

export const INITIAL_FILES: FileEntry[] = [
  { id: 'docs', name: 'Documents', kind: 'folder', size: '4 items', modified: 'Today' },
  {
    id: 'design',
    name: 'NexiOS design tokens.json',
    kind: 'document',
    size: '18 KB',
    modified: 'Today',
    content: 'Design token export used by the prototype.',
  },
  {
    id: 'research',
    name: 'Platform research matrix.md',
    kind: 'document',
    size: '42 KB',
    modified: 'Today',
    content: 'Research summary linking interface principles to implementation.',
  },
  { id: 'wallpaper', name: 'Aurora wallpaper.png', kind: 'image', size: '2.1 MB', modified: 'Yesterday' },
  { id: 'recording', name: 'Voice memo demo.m4a', kind: 'audio', size: '1.4 MB', modified: 'Yesterday' },
  { id: 'video', name: 'Tablet multitasking capture.mp4', kind: 'video', size: '8.6 MB', modified: 'Monday' },
  { id: 'logs', name: 'Verification logs', kind: 'folder', size: '3 items', modified: 'Today' },
];

export const INITIAL_THREADS: DirectThread[] = [
  {
    id: 'ari',
    name: 'Ari',
    preview: 'Transport boundary is ready for integration testing.',
    transport: 'local-development',
  },
  {
    id: 'nexiloop-desk',
    name: 'NexiloopOS desk',
    preview: 'No desktop transport is configured yet.',
    transport: 'local-development',
  },
];

export const INITIAL_DEVICES: ConnectDevice[] = [
  {
    id: 'loop-dev',
    name: 'NexiloopOS development laptop',
    platform: 'NexiloopOS',
    paired: false,
    connected: false,
    trusted: false,
    capabilities: ['file transfer', 'clipboard sync', 'notification relay', 'link handoff'],
  },
  {
    id: 'tablet-peer',
    name: 'NexiOS tablet emulator',
    platform: 'NexiOS',
    paired: false,
    connected: false,
    trusted: false,
    capabilities: ['presence', 'link handoff'],
  },
];

export const PERMISSION_LABELS: Record<PermissionKind, string> = {
  camera: 'Camera',
  microphone: 'Microphone',
  location: 'Location',
  notifications: 'Notifications',
  files: 'Files and media',
  contacts: 'Contacts',
  background: 'Background activity',
};

export const ACCENTS = ['#0A84FF', '#7A5CFF', '#00B8A9', '#F55D3E', '#F4B942', '#F5F5F7'];
export const WALLPAPERS = ['aurora', 'graphite', 'dune', 'meadow'] as const;
