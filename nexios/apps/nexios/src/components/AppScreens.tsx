import { type FormEvent, type ReactNode, useEffect, useState } from 'react';
import { AI_PROVIDERS } from '../system/ai';
import { ACCENTS, APP_DEFINITIONS, PERMISSION_LABELS, WALLPAPERS } from '../system/data';
import { messageTransportDisclosure, searchMessages } from '../system/direct';
import { useNexiStore } from '../system/store';
import type { AppId, ConnectivityKey, PermissionKind } from '../system/types';
import { EmptyState, ProgressBar, Section, SettingRow, Toggle } from './controls';

function AppFrame({ app, children }: { app: AppId; children: ReactNode }) {
  const def = APP_DEFINITIONS.find((item) => item.id === app);
  const closeApps = useNexiStore((s) => s.closeApps);
  return (
    <div className="nx-app-frame">
      <header className="nx-app-header">
        <div>
          <small>{def?.summary}</small>
          <h2>{def?.name}</h2>
        </div>
        <button type="button" aria-label="Close app" onClick={closeApps}>
          ×
        </button>
      </header>
      <div className="nx-app-content">{children}</div>
    </div>
  );
}

export function SettingsApp() {
  const deviceName = useNexiStore((s) => s.deviceName);
  const setDeviceName = useNexiStore((s) => s.setDeviceName);
  const connectivity = useNexiStore((s) => s.connectivity);
  const toggleConnectivity = useNexiStore((s) => s.toggleConnectivity);
  const brightness = useNexiStore((s) => s.brightness);
  const setBrightness = useNexiStore((s) => s.setBrightness);
  const prefs = useNexiStore((s) => s.preferences);
  const updatePreferences = useNexiStore((s) => s.updatePreferences);
  const deviceClass = useNexiStore((s) => s.deviceClass);
  const setDeviceClass = useNexiStore((s) => s.setDeviceClass);
  return (
    <div className="nx-two-column-settings">
      <nav className="nx-settings-index" aria-label="Settings sections">
        {['Network', 'Display', 'Battery', 'Accessibility', 'System', 'About'].map((x) => (
          <a key={x} href={`#${x.toLowerCase()}`}>
            {x}
          </a>
        ))}
      </nav>
      <div>
        <Section
          title="Network and connectivity"
          detail="Toggles control the prototype connectivity model. No radio hardware is present in this web/Electron verification environment."
        >
          {(['wifi', 'bluetooth', 'airplane', 'hotspot'] as ConnectivityKey[]).map((key) => (
            <SettingRow
              key={key}
              label={(key[0] ?? key).toUpperCase() + key.slice(1)}
              detail={connectivity[key] ? 'Enabled' : 'Disabled'}
            >
              <Toggle checked={connectivity[key]} onChange={() => toggleConnectivity(key)} label={key} />
            </SettingRow>
          ))}
        </Section>
        <Section
          title="Display and accessibility"
          detail="Scaling, contrast, motion, and transparency affect the shell immediately."
        >
          <SettingRow label="Brightness" detail={`${brightness}%`}>
            <input
              type="range"
              min="0"
              max="100"
              value={brightness}
              onChange={(e) => setBrightness(Number(e.target.value))}
              aria-label="Brightness"
            />
          </SettingRow>
          <SettingRow label="Font scale" detail={`${Math.round(prefs.fontScale * 100)}%`}>
            <input
              type="range"
              min="85"
              max="130"
              value={prefs.fontScale * 100}
              onChange={(e) => updatePreferences({ fontScale: Number(e.target.value) / 100 })}
              aria-label="Font scale"
            />
          </SettingRow>
          <SettingRow label="Reduce motion" detail="Limits nonessential animated transitions.">
            <Toggle
              checked={prefs.reducedMotion}
              onChange={(reducedMotion) => updatePreferences({ reducedMotion })}
              label="Reduce motion"
            />
          </SettingRow>
          <SettingRow label="Reduce transparency" detail="Uses denser surfaces for legibility.">
            <Toggle
              checked={prefs.reducedTransparency}
              onChange={(reducedTransparency) => updatePreferences({ reducedTransparency })}
              label="Reduce transparency"
            />
          </SettingRow>
        </Section>
        <Section
          title="System"
          detail="Prototype hardware mode is explicit so screenshots are labelled correctly."
        >
          <SettingRow label="Device name" detail="Used by setup and Connect identity.">
            <input
              value={deviceName}
              onChange={(e) => setDeviceName(e.target.value)}
              aria-label="Device name"
            />
          </SettingRow>
          <SettingRow
            label="Emulated form factor"
            detail="Switches the shell layout; it does not emulate hardware capabilities."
          >
            <select
              value={deviceClass}
              onChange={(e) => setDeviceClass(e.target.value as 'phone' | 'tablet')}
              aria-label="Emulated form factor"
            >
              <option value="phone">Phone</option>
              <option value="tablet">Tablet</option>
            </select>
          </SettingRow>
        </Section>
        <Section title="About" detail="Honest build identity.">
          <div className="nx-about-grid">
            <span>Product</span>
            <strong>NexiOS system prototype</strong>
            <span>Target foundation</span>
            <strong>AOSP / Android latest release branch</strong>
            <span>Verification build</span>
            <strong>React + TypeScript interactive platform prototype</strong>
            <span>GMS / Play certification</span>
            <strong>Not present, not claimed</strong>
          </div>
        </Section>
      </div>
    </div>
  );
}

export function PersonalizationApp() {
  const prefs = useNexiStore((s) => s.preferences);
  const update = useNexiStore((s) => s.updatePreferences);
  return (
    <div>
      <Section title="Appearance" detail="Accent is a state colour; structural surfaces remain graphite.">
        <SettingRow label="Theme" detail="Applied across the shell.">
          <select
            value={prefs.theme}
            onChange={(e) => update({ theme: e.target.value as 'dark' | 'light' })}
            aria-label="Theme"
          >
            <option value="dark">Dark</option>
            <option value="light">Light</option>
          </select>
        </SettingRow>
        <div className="nx-swatches" role="radiogroup" aria-label="Accent colour">
          {ACCENTS.map((accent) => (
            <button
              key={accent}
              type="button"
              className={prefs.accent === accent ? 'selected' : ''}
              style={{ background: accent }}
              aria-label={`Accent ${accent}`}
              onClick={() => update({ accent })}
            />
          ))}
        </div>
        <div className="nx-wallpaper-picker">
          {WALLPAPERS.map((wallpaper) => (
            <button
              key={wallpaper}
              type="button"
              data-wallpaper={wallpaper}
              className={prefs.wallpaper === wallpaper ? 'selected' : ''}
              onClick={() => update({ wallpaper })}
            >
              {wallpaper}
            </button>
          ))}
        </div>
      </Section>
      <Section
        title="Materials and icons"
        detail="Reduced transparency always wins over decorative translucency."
      >
        <SettingRow
          label="Surface material"
          detail="Glass uses restrained blur and adaptive density in the prototype."
        >
          <select
            value={prefs.material}
            onChange={(e) => update({ material: e.target.value as typeof prefs.material })}
            aria-label="Surface material"
          >
            <option value="glass">Glass</option>
            <option value="translucent">Translucent</option>
            <option value="solid">Solid</option>
          </select>
        </SettingRow>
        <SettingRow label="Icon style" detail="Changes icon treatment across launcher surfaces.">
          <select
            value={prefs.iconStyle}
            onChange={(e) => update({ iconStyle: e.target.value as typeof prefs.iconStyle })}
            aria-label="Icon style"
          >
            <option value="prism">Prism</option>
            <option value="mono">Mono</option>
            <option value="dot">Dot</option>
          </select>
        </SettingRow>
      </Section>
      <Section title="Home and motion" detail="Settings persist in local storage.">
        <SettingRow label="Home columns" detail={`${prefs.homeColumns} columns on phone`}>
          <input
            type="range"
            min="4"
            max="6"
            value={prefs.homeColumns}
            onChange={(e) => update({ homeColumns: Number(e.target.value) })}
            aria-label="Home columns"
          />
        </SettingRow>
        <SettingRow label="Animation intensity" detail={`${Math.round(prefs.animationIntensity * 100)}%`}>
          <input
            type="range"
            min="0"
            max="100"
            value={prefs.animationIntensity * 100}
            onChange={(e) => update({ animationIntensity: Number(e.target.value) / 100 })}
            aria-label="Animation intensity"
          />
        </SettingRow>
        <SettingRow label="Reduced motion" detail="Accessibility preference.">
          <Toggle
            checked={prefs.reducedMotion}
            onChange={(reducedMotion) => update({ reducedMotion })}
            label="Reduced motion"
          />
        </SettingRow>
      </Section>
    </div>
  );
}

export function PrivacyApp() {
  const permissions = useNexiStore((s) => s.permissions);
  const setPermission = useNexiStore((s) => s.setPermission);
  const prefs = useNexiStore((s) => s.preferences);
  const updatePreferences = useNexiStore((s) => s.updatePreferences);
  const aiNetwork = useNexiStore((s) => s.aiNetworkProcessing);
  const setAiNetwork = useNexiStore((s) => s.setAiNetworkProcessing);
  const devices = useNexiStore((s) => s.connectDevices);
  const revoke = useNexiStore((s) => s.revokeConnectDevice);
  return (
    <div>
      <Section
        title="Permission manager"
        detail="These controls govern the prototype's declared capability boundaries; no real sensor history is fabricated."
      >
        {APP_DEFINITIONS.filter((app) => app.permissions.length > 0).map((app) => (
          <div key={app.id} className="nx-permission-card">
            <strong>{app.name}</strong>
            {app.permissions.map((permission: PermissionKind) => (
              <SettingRow
                key={permission}
                label={PERMISSION_LABELS[permission]}
                detail={permissions[app.id]?.[permission] ? 'Allowed' : 'Not allowed'}
              >
                <Toggle
                  checked={!!permissions[app.id]?.[permission]}
                  onChange={(granted) => setPermission(app.id, permission, granted)}
                  label={`${app.name} ${PERMISSION_LABELS[permission]}`}
                />
              </SettingRow>
            ))}
          </div>
        ))}
      </Section>
      <Section title="Privacy controls" detail="Only real prototype state is displayed.">
        <SettingRow label="Hide sensitive notifications" detail="Applied on lock screen and shade previews.">
          <Toggle
            checked={prefs.sensitiveNotificationsHidden}
            onChange={(sensitiveNotificationsHidden) => updatePreferences({ sensitiveNotificationsHidden })}
            label="Hide sensitive notifications"
          />
        </SettingRow>
        <SettingRow
          label="Diagnostics"
          detail="Off by default. This prototype does not include an analytics pipeline."
        >
          <Toggle
            checked={prefs.diagnosticsEnabled}
            onChange={(diagnosticsEnabled) => updatePreferences({ diagnosticsEnabled })}
            label="Diagnostics"
          />
        </SettingRow>
        <SettingRow
          label="Network AI processing"
          detail="Unavailable until a remote provider is configured; this preference is explicit."
        >
          <Toggle checked={aiNetwork} onChange={setAiNetwork} label="Network AI processing" />
        </SettingRow>
      </Section>
      <Section
        title="Connected devices"
        detail="Revocation immediately removes trust in the local connection model."
      >
        {devices.filter((d) => d.paired).length === 0 ? (
          <EmptyState
            title="No paired devices"
            body="Pair a device in Nexiloop Connect before managing trust here."
          />
        ) : null}
        {devices
          .filter((d) => d.paired)
          .map((device) => (
            <SettingRow
              key={device.id}
              label={device.name}
              detail={`${device.platform} · ${device.connected ? 'connected' : 'disconnected'}`}
            >
              <button type="button" onClick={() => revoke(device.id)}>
                Revoke
              </button>
            </SettingRow>
          ))}
      </Section>
    </div>
  );
}

export function FilesApp() {
  const files = useNexiStore((s) => s.files);
  const [query, setQuery] = useState('');
  const filtered = files.filter((file) => file.name.toLowerCase().includes(query.toLowerCase()));
  return (
    <div>
      <label className="nx-search">
        <span>Search files</span>
        <input
          value={query}
          onChange={(e) => setQuery(e.target.value)}
          placeholder="Search local demo files"
        />
      </label>
      <div className="nx-file-list">
        {filtered.map((file) => (
          <article key={file.id} className="nx-file-row">
            <span className="nx-file-kind">
              {file.kind === 'folder' ? '▣' : file.kind === 'image' ? '▧' : '□'}
            </span>
            <div>
              <strong>{file.name}</strong>
              <small>
                {file.kind} · {file.size} · {file.modified}
              </small>
              {file.content ? <p>{file.content}</p> : null}
            </div>
          </article>
        ))}
      </div>
      {filtered.length === 0 ? (
        <EmptyState title="No files found" body="Search is scoped to the local demo file index." />
      ) : null}
    </div>
  );
}

export function DirectApp() {
  const threads = useNexiStore((s) => s.threads);
  const messages = useNexiStore((s) => s.messages);
  const addMessage = useNexiStore.setState;
  const [active, setActive] = useState(threads[0]?.id ?? 'ari');
  const [text, setText] = useState('');
  const [query, setQuery] = useState('');
  const visible = searchMessages(
    messages.filter((m) => m.threadId === active),
    query,
  );
  const send = (e: FormEvent) => {
    e.preventDefault();
    const message = text.trim();
    if (!message) return;
    const entry = {
      id: `m-${Date.now()}`,
      threadId: active,
      author: 'me' as const,
      text: message,
      sentAt: new Date().toISOString(),
      state: 'local-only' as const,
    };
    addMessage((s) => ({ messages: [...s.messages, entry] }));
    setText('');
  };
  return (
    <div className="nx-direct">
      <aside>
        <label className="nx-search">
          <span>Search messages</span>
          <input value={query} onChange={(e) => setQuery(e.target.value)} placeholder="Search" />
        </label>
        {threads.map((thread) => (
          <button
            key={thread.id}
            type="button"
            className={active === thread.id ? 'active' : ''}
            onClick={() => setActive(thread.id)}
          >
            <strong>{thread.name}</strong>
            <span>{thread.preview}</span>
          </button>
        ))}
      </aside>
      <main>
        <div className="nx-transport-warning">
          Local development transport. Messages are not delivered to real users or a backend.
        </div>
        <div className="nx-message-list">
          {visible.map((message) => (
            <article key={message.id} className={message.author}>
              <p>{message.text}</p>
              <small>
                {new Date(message.sentAt).toLocaleTimeString()} · {messageTransportDisclosure(message.state)}
              </small>
            </article>
          ))}
        </div>
        <form onSubmit={send} className="nx-composer">
          <input value={text} onChange={(e) => setText(e.target.value)} placeholder="Message locally" />
          <button type="submit">Send</button>
        </form>
      </main>
    </div>
  );
}

export function ConnectApp() {
  const [pairingCodes, setPairingCodes] = useState<Record<string, string>>({});
  const devices = useNexiStore((s) => s.connectDevices);
  const scanning = useNexiStore((s) => s.connectScanning);
  const setScanning = useNexiStore((s) => s.setConnectScanning);
  const pair = useNexiStore((s) => s.pairConnectDevice);
  const disconnect = useNexiStore((s) => s.disconnectConnectDevice);
  const revoke = useNexiStore((s) => s.revokeConnectDevice);
  const clipboard = useNexiStore((s) => s.clipboardSyncEnabled);
  const setClipboard = useNexiStore((s) => s.setClipboardSync);
  const relay = useNexiStore((s) => s.notificationRelayEnabled);
  const setRelay = useNexiStore((s) => s.setNotificationRelay);
  return (
    <div>
      <div className="nx-transport-warning">
        Transport status: local development boundary only. Discovery does not claim real LAN devices; entries
        are explicit development fixtures.
      </div>
      <Section
        title="Discovery and pairing"
        detail="Pairing requires the development fixture code 246810 and can be revoked. Production pairing must use authenticated cryptographic identities."
      >
        <SettingRow
          label="Development discovery"
          detail={scanning ? 'Scanning fixture transport' : 'Stopped'}
        >
          <Toggle checked={scanning} onChange={setScanning} label="Development discovery" />
        </SettingRow>
        {devices.map((device) => (
          <article key={device.id} className="nx-device-card">
            <div>
              <strong>{device.name}</strong>
              <span>
                {device.platform} ·{' '}
                {device.paired
                  ? device.connected
                    ? 'paired and connected'
                    : 'paired, disconnected'
                  : scanning
                    ? 'visible development fixture'
                    : 'not visible until discovery starts'}
              </span>
            </div>
            <small>{device.capabilities.join(' · ')}</small>
            <div>
              {!device.paired ? (
                <>
                  <input
                    aria-label={`Pairing code for ${device.name}`}
                    inputMode="numeric"
                    placeholder="Fixture code"
                    value={pairingCodes[device.id] ?? ''}
                    onChange={(e) =>
                      setPairingCodes((codes) => ({
                        ...codes,
                        [device.id]: e.target.value.replace(/\D/g, '').slice(0, 6),
                      }))
                    }
                  />
                  <button
                    type="button"
                    disabled={!scanning}
                    onClick={() => pair(device.id, pairingCodes[device.id] ?? '')}
                  >
                    Pair
                  </button>
                </>
              ) : null}
              {device.paired && device.connected ? (
                <button type="button" onClick={() => disconnect(device.id)}>
                  Disconnect
                </button>
              ) : null}
              {device.paired ? (
                <button type="button" className="danger" onClick={() => revoke(device.id)}>
                  Revoke trust
                </button>
              ) : null}
            </div>
          </article>
        ))}
      </Section>
      <Section
        title="Session permissions"
        detail="Disabled by default; production encryption is documented but not implemented in this prototype."
      >
        <SettingRow label="Clipboard synchronisation" detail="No clipboard data leaves this prototype.">
          <Toggle checked={clipboard} onChange={setClipboard} label="Clipboard synchronisation" />
        </SettingRow>
        <SettingRow label="Notification relay" detail="No relay backend is configured.">
          <Toggle checked={relay} onChange={setRelay} label="Notification relay" />
        </SettingRow>
      </Section>
    </div>
  );
}

export function AiApp() {
  const providerId = useNexiStore((s) => s.aiProviderId);
  const setProvider = useNexiStore((s) => s.setAiProvider);
  const messages = useNexiStore((s) => s.aiMessages);
  const ask = useNexiStore((s) => s.askAi);
  const cancel = useNexiStore((s) => s.cancelAi);
  const running = useNexiStore((s) => s.aiTaskRunning);
  const retain = useNexiStore((s) => s.aiRetainHistory);
  const setRetain = useNexiStore((s) => s.setAiRetainHistory);
  const [text, setText] = useState('');
  const provider = AI_PROVIDERS.find((p) => p.id === providerId) ?? AI_PROVIDERS[0]!;
  const send = (e: FormEvent) => {
    e.preventDefault();
    void ask(text);
    setText('');
  };
  return (
    <div className="nx-ai-app">
      <aside>
        {AI_PROVIDERS.map((item) => (
          <button
            key={item.id}
            type="button"
            className={item.id === providerId ? 'active provider' : 'provider'}
            onClick={() => setProvider(item.id)}
            disabled={!item.configured && item.id !== providerId}
          >
            <strong>{item.label}</strong>
            <span>
              {item.network ? 'Network provider' : 'Local/no network'} ·{' '}
              {item.configured ? 'configured' : 'not configured'}
            </span>
          </button>
        ))}
        <div className="nx-disclosure">
          <strong>Disclosure</strong>
          <span>{provider.disclosure}</span>
        </div>
        <SettingRow
          label="Retain conversation history"
          detail="When off, new exchanges are not persisted after the session state save."
        >
          <Toggle checked={retain} onChange={setRetain} label="Retain conversation history" />
        </SettingRow>
      </aside>
      <main>
        <div className="nx-message-list ai">
          {messages.map((message) => (
            <article key={message.id} className={message.role}>
              <p>{message.text}</p>
              <small>
                {message.role} · {new Date(message.createdAt).toLocaleTimeString()}
              </small>
            </article>
          ))}
          {running ? (
            <article className="assistant pending">
              <p>Working… cancellable deterministic task.</p>
              <ProgressBar value={54} label="AI task progress" />
            </article>
          ) : null}
        </div>
        <form className="nx-composer" onSubmit={send}>
          <input value={text} onChange={(e) => setText(e.target.value)} placeholder="Ask Nexi AI" />
          {running ? (
            <button type="button" onClick={cancel}>
              Cancel
            </button>
          ) : (
            <button type="submit">Send</button>
          )}
        </form>
      </main>
    </div>
  );
}

export function NotesApp() {
  const notes = useNexiStore((s) => s.notes);
  const addNote = useNexiStore((s) => s.addNote);
  const updateNote = useNexiStore((s) => s.updateNote);
  const deleteNote = useNexiStore((s) => s.deleteNote);
  const [activeId, setActiveId] = useState(notes[0]?.id ?? '');
  const active = notes.find((n) => n.id === activeId) ?? notes[0];
  return (
    <div className="nx-notes">
      <aside>
        <button
          type="button"
          onClick={() => {
            addNote('Untitled note', '');
            setTimeout(() => setActiveId(useNexiStore.getState().notes[0]?.id ?? ''), 0);
          }}
        >
          New note
        </button>
        {notes.map((note) => (
          <button
            key={note.id}
            type="button"
            className={active?.id === note.id ? 'active' : ''}
            onClick={() => setActiveId(note.id)}
          >
            <strong>{note.title}</strong>
            <span>{new Date(note.updatedAt).toLocaleDateString()}</span>
          </button>
        ))}
      </aside>
      {active ? (
        <main>
          <input
            aria-label="Note title"
            value={active.title}
            onChange={(e) => updateNote(active.id, { title: e.target.value })}
          />
          <textarea
            aria-label="Note body"
            value={active.body}
            onChange={(e) => updateNote(active.id, { body: e.target.value })}
          />
          <button type="button" className="danger" onClick={() => deleteNote(active.id)}>
            Delete note
          </button>
        </main>
      ) : (
        <EmptyState title="No notes" body="Create a local note to begin." />
      )}
    </div>
  );
}

export function ClockApp() {
  const timerSeconds = useNexiStore((s) => s.timerSeconds);
  const startTimer = useNexiStore((s) => s.startTimer);
  const pauseTimer = useNexiStore((s) => s.pauseTimer);
  const resetTimer = useNexiStore((s) => s.resetTimer);
  const tickTimer = useNexiStore((s) => s.tickTimer);
  const stopwatchSeconds = useNexiStore((s) => s.stopwatchSeconds);
  const tickStopwatch = useNexiStore((s) => s.tickStopwatch);
  const resetStopwatch = useNexiStore((s) => s.resetStopwatch);
  const [stopwatchRunning, setStopwatchRunning] = useState(false);
  const dynamic = useNexiStore((s) => s.dynamic);
  useEffect(() => {
    if (dynamic.kind !== 'timer' || !dynamic.running) return;
    const t = setInterval(tickTimer, 1000);
    return () => clearInterval(t);
  }, [dynamic.kind, dynamic.running, tickTimer]);
  useEffect(() => {
    if (!stopwatchRunning) return;
    const t = setInterval(tickStopwatch, 1000);
    return () => clearInterval(t);
  }, [stopwatchRunning, tickStopwatch]);
  const fmt = (seconds: number) => `${Math.floor(seconds / 60)}:${String(seconds % 60).padStart(2, '0')}`;
  return (
    <div className="nx-clock-grid">
      <section>
        <small>Current time</small>
        <strong>{new Date().toLocaleTimeString()}</strong>
        <span>System clock</span>
      </section>
      <section>
        <small>Timer</small>
        <strong>{fmt(timerSeconds)}</strong>
        <div>
          <button type="button" onClick={() => startTimer(300)}>
            5 min
          </button>
          <button type="button" onClick={() => startTimer(600)}>
            10 min
          </button>
          <button type="button" onClick={pauseTimer}>
            Pause
          </button>
          <button type="button" onClick={resetTimer}>
            Reset
          </button>
        </div>
      </section>
      <section>
        <small>Stopwatch</small>
        <strong>{fmt(stopwatchSeconds)}</strong>
        <div>
          <button type="button" onClick={() => setStopwatchRunning(!stopwatchRunning)}>
            {stopwatchRunning ? 'Pause' : 'Start'}
          </button>
          <button type="button" onClick={resetStopwatch}>
            Reset
          </button>
        </div>
      </section>
      <section>
        <small>Alarms</small>
        <strong>Not scheduled</strong>
        <span>No background alarm service exists in this prototype.</span>
      </section>
    </div>
  );
}

export function CalculatorApp() {
  const [expression, setExpression] = useState('');
  const [result, setResult] = useState('');
  const evaluate = () => {
    if (!/^[0-9+\-*/().\s%]+$/.test(expression)) {
      setResult('Invalid expression');
      return;
    }
    try {
      const value = Function(`"use strict"; return (${expression.replace(/%/g, '/100')})`)() as number;
      setResult(Number.isFinite(value) ? String(Math.round(value * 1e10) / 1e10) : 'Undefined');
    } catch {
      setResult('Invalid expression');
    }
  };
  return (
    <div className="nx-calculator">
      <input
        aria-label="Calculator expression"
        value={expression}
        onChange={(e) => setExpression(e.target.value)}
        placeholder="12 + 8 × 2"
        onKeyDown={(e) => e.key === 'Enter' && evaluate()}
      />
      <output>{result || 'Result'}</output>
      <div>
        {['7', '8', '9', '/', '4', '5', '6', '*', '1', '2', '3', '-', '0', '.', '(', ')', '+'].map((key) => (
          <button key={key} type="button" onClick={() => setExpression((x) => x + key)}>
            {key}
          </button>
        ))}
        <button type="button" onClick={() => setExpression('')}>
          C
        </button>
        <button type="button" onClick={evaluate}>
          =
        </button>
      </div>
    </div>
  );
}

export function GalleryApp() {
  const files = useNexiStore((s) => s.files);
  const media = files.filter((f) => f.kind === 'image' || f.kind === 'video');
  return (
    <div>
      <div className="nx-gallery-grid">
        {media.map((item, index) => (
          <button key={item.id} type="button" className="nx-media-tile" data-index={index}>
            <span>{item.kind === 'image' ? 'Image' : 'Video'}</span>
            <strong>{item.name}</strong>
          </button>
        ))}
      </div>
      <p className="nx-muted">
        Generated placeholder tiles represent file metadata only; no user photos are present in this
        environment.
      </p>
    </div>
  );
}

export function BrowserApp() {
  const [url, setUrl] = useState('https://source.android.com/docs/setup/start/requirements');
  return (
    <div className="nx-browser">
      <form className="nx-composer" onSubmit={(e) => e.preventDefault()}>
        <input aria-label="Address" value={url} onChange={(e) => setUrl(e.target.value)} />
        <button type="button" onClick={() => window.open(url, '_blank', 'noopener,noreferrer')}>
          Open externally
        </button>
      </form>
      <div className="nx-reader-card">
        <strong>Browser integration boundary</strong>
        <p>
          The prototype does not embed a privileged browser engine or claim web compatibility. Links open in
          the host browser for verification.
        </p>
        <p>Suggested reference: AOSP build requirements and Android developer documentation.</p>
      </div>
    </div>
  );
}

export function UpdaterApp() {
  return (
    <div>
      <Section
        title="Update status"
        detail="No production update server, signing key, OTA package, or verified-boot integration is configured."
      >
        <div className="nx-about-grid">
          <span>Current image</span>
          <strong>Interactive prototype, not a bootable Android system image</strong>
          <span>Update channel</span>
          <strong>Not configured</strong>
          <span>Verified boot</span>
          <strong>Designed only; requires device and signing integration</strong>
          <span>Rollback</span>
          <strong>Not implemented; documented as a blocker</strong>
        </div>
      </Section>
      <Section
        title="Recovery guidance"
        detail="Do not flash any physical device from this repository state."
      >
        <p className="nx-muted">
          A physical-device build requires a selected device tree, vendor blobs, unlocked bootloader workflow,
          backups, signing decisions, and explicit user authorisation.
        </p>
      </Section>
    </div>
  );
}

export function PhoneApp() {
  const [digits, setDigits] = useState('');
  return (
    <div className="nx-phone">
      <output>{digits || 'Dialer'}</output>
      <div className="nx-dialpad">
        {['1', '2', '3', '4', '5', '6', '7', '8', '9', '*', '0', '#'].map((key) => (
          <button key={key} type="button" onClick={() => setDigits((d) => d + key)}>
            {key}
          </button>
        ))}
      </div>
      <div className="nx-transport-warning">
        No telephony modem or carrier service is available in this environment. Emergency calling is not
        implemented and must not be tested here.
      </div>
    </div>
  );
}

export function ContactsApp() {
  const granted = useNexiStore((s) => !!s.permissions.contacts?.contacts);
  return granted ? (
    <div className="nx-file-list">
      {['Ari — local development contact', 'NexiloopOS desk — device identity', 'Mina — sample contact'].map(
        (name) => (
          <article key={name} className="nx-file-row">
            <span className="nx-file-kind">◍</span>
            <div>
              <strong>{name}</strong>
              <small>Local sample contact</small>
            </div>
          </article>
        ),
      )}
    </div>
  ) : (
    <EmptyState
      title="Contacts permission off"
      body="Enable Contacts permission in Privacy to view sample local contacts."
    />
  );
}

export function AppScreen({ app }: { app: AppId }) {
  const body = (() => {
    switch (app) {
      case 'settings':
        return <SettingsApp />;
      case 'personalization':
        return <PersonalizationApp />;
      case 'privacy':
        return <PrivacyApp />;
      case 'files':
        return <FilesApp />;
      case 'direct':
        return <DirectApp />;
      case 'connect':
        return <ConnectApp />;
      case 'ai':
        return <AiApp />;
      case 'notes':
        return <NotesApp />;
      case 'clock':
        return <ClockApp />;
      case 'calculator':
        return <CalculatorApp />;
      case 'gallery':
        return <GalleryApp />;
      case 'browser':
        return <BrowserApp />;
      case 'updater':
        return <UpdaterApp />;
      case 'phone':
        return <PhoneApp />;
      case 'contacts':
        return <ContactsApp />;
    }
  })();
  return <AppFrame app={app}>{body}</AppFrame>;
}
