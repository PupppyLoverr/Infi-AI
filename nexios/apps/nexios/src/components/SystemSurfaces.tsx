import { useNexiStore } from '../system/store';
import type { ConnectivityKey } from '../system/types';
import { ProgressBar, Toggle } from './controls';

export function StatusBar() {
  const connectivity = useNexiStore((s) => s.connectivity);
  const setOverlay = useNexiStore((s) => s.setOverlay);
  const shadeOpen = useNexiStore((s) => s.notificationShadeOpen);
  const controlOpen = useNexiStore((s) => s.controlCenterOpen);
  const time = new Date().toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
  return (
    <div className="nx-statusbar">
      <button
        type="button"
        aria-label="Open notifications"
        onClick={() => setOverlay(shadeOpen ? null : 'shade')}
      >
        {time}
      </button>
      <div className="nx-status-icons">
        <span>{connectivity.airplane ? 'AIR' : connectivity.wifi ? 'Wi‑Fi' : 'Offline'}</span>
        <span>{connectivity.bluetooth ? 'BT' : 'BT off'}</span>
        <span>{connectivity.powerSaver ? 'Saver' : '82%'}</span>
      </div>
      <button
        type="button"
        aria-label="Open control centre"
        onClick={() => setOverlay(controlOpen ? null : 'control')}
      >
        Controls
      </button>
    </div>
  );
}

export function NexiDynamic() {
  const dynamic = useNexiStore((s) => s.dynamic);
  const expanded = useNexiStore((s) => s.dynamicExpanded);
  const setExpanded = useNexiStore((s) => s.setDynamicExpanded);
  const toggleMedia = useNexiStore((s) => s.toggleMedia);
  const cancelAi = useNexiStore((s) => s.cancelAi);
  const openApp = useNexiStore((s) => s.openApp);
  return (
    <div className={`nx-dynamic ${expanded ? 'expanded' : ''}`} data-kind={dynamic.kind}>
      <button
        type="button"
        className="nx-dynamic-summary"
        aria-expanded={expanded}
        onClick={() => setExpanded(!expanded)}
      >
        <span className={`nx-activity-dot ${dynamic.running ? 'live' : ''}`} />
        <strong>{dynamic.title}</strong>
        <small>{dynamic.detail}</small>
      </button>
      {expanded ? (
        <div className="nx-dynamic-detail">
          <ProgressBar value={dynamic.progress} label={`${dynamic.title} progress`} />
          <div className="nx-dynamic-actions">
            {dynamic.kind === 'media' ? (
              <button type="button" onClick={toggleMedia}>
                {dynamic.running ? 'Pause' : 'Resume'}
              </button>
            ) : null}
            {dynamic.kind === 'timer' ? (
              <button type="button" onClick={() => openApp('clock')}>
                Open Clock
              </button>
            ) : null}
            {dynamic.kind === 'ai' ? (
              <button type="button" onClick={cancelAi}>
                Cancel task
              </button>
            ) : null}
            {dynamic.kind === 'connect' || dynamic.kind === 'transfer' ? (
              <button type="button" onClick={() => openApp('connect')}>
                Open Connect
              </button>
            ) : null}
            <button type="button" className="ghost" onClick={() => setExpanded(false)}>
              Close
            </button>
          </div>
          <p>
            Live activities update only when their owning prototype service changes state. Hardware cutout
            adaptation is represented by centered and offset layouts.
          </p>
        </div>
      ) : null}
    </div>
  );
}

const TILE_LABELS: Record<ConnectivityKey, string> = {
  wifi: 'Wi‑Fi',
  bluetooth: 'Bluetooth',
  airplane: 'Airplane',
  hotspot: 'Hotspot',
  flashlight: 'Flashlight',
  rotation: 'Rotation',
  darkMode: 'Dark mode',
  powerSaver: 'Power saver',
};

export function ControlCenter() {
  const open = useNexiStore((s) => s.controlCenterOpen);
  const connectivity = useNexiStore((s) => s.connectivity);
  const toggle = useNexiStore((s) => s.toggleConnectivity);
  const brightness = useNexiStore((s) => s.brightness);
  const setBrightness = useNexiStore((s) => s.setBrightness);
  const volume = useNexiStore((s) => s.volume);
  const setVolume = useNexiStore((s) => s.setVolume);
  const order = useNexiStore((s) => s.preferences.quickTileOrder);
  const dynamic = useNexiStore((s) => s.dynamic);
  const toggleMedia = useNexiStore((s) => s.toggleMedia);
  const setOverlay = useNexiStore((s) => s.setOverlay);
  if (!open) return null;
  return (
    <div className="nx-shade-layer" role="dialog" aria-label="Control centre">
      <div className="nx-control-center">
        <header>
          <div>
            <strong>Control centre</strong>
            <span>Controls mutate prototype system state and persist locally.</span>
          </div>
          <button type="button" aria-label="Close control centre" onClick={() => setOverlay(null)}>
            ×
          </button>
        </header>
        <div className="nx-tile-grid">
          {order.map((key) => (
            <button
              key={key}
              type="button"
              className={`nx-tile ${connectivity[key] ? 'active' : ''}`}
              onClick={() => toggle(key)}
              aria-pressed={connectivity[key]}
            >
              <span>{TILE_LABELS[key]}</span>
              <small>{connectivity[key] ? 'On' : 'Off'}</small>
            </button>
          ))}
        </div>
        <div className="nx-slider-row">
          <span>Brightness</span>
          <input
            aria-label="Brightness"
            type="range"
            min="0"
            max="100"
            value={brightness}
            onChange={(e) => setBrightness(Number(e.target.value))}
          />
          <output>{brightness}%</output>
        </div>
        <div className="nx-slider-row">
          <span>Volume</span>
          <input
            aria-label="Volume"
            type="range"
            min="0"
            max="100"
            value={volume}
            onChange={(e) => setVolume(Number(e.target.value))}
          />
          <output>{volume}%</output>
        </div>
        <div className="nx-media-card">
          <div>
            <strong>{dynamic.kind === 'media' ? dynamic.title : 'No active media session'}</strong>
            <span>
              {dynamic.kind === 'media' ? dynamic.detail : 'Media controls appear when playback starts.'}
            </span>
          </div>
          <button type="button" onClick={toggleMedia}>
            {dynamic.running ? 'Pause' : 'Play'}
          </button>
        </div>
        <div className="nx-privacy-strip">
          <span>Camera access: no active hardware session</span>
          <span>Microphone access: no active hardware session</span>
        </div>
      </div>
    </div>
  );
}

export function NotificationShade() {
  const open = useNexiStore((s) => s.notificationShadeOpen);
  const notifications = useNexiStore((s) => s.notifications);
  const dismiss = useNexiStore((s) => s.dismissNotification);
  const action = useNexiStore((s) => s.runNotificationAction);
  const hidden = useNexiStore((s) => s.preferences.sensitiveNotificationsHidden);
  const updatePreferences = useNexiStore((s) => s.updatePreferences);
  const setOverlay = useNexiStore((s) => s.setOverlay);
  if (!open) return null;
  const groups = notifications.reduce<Record<string, typeof notifications>>((acc, item) => {
    acc[item.group] = [...(acc[item.group] ?? []), item];
    return acc;
  }, {});
  return (
    <div className="nx-shade-layer notifications" role="dialog" aria-label="Notification shade">
      <div className="nx-notification-panel">
        <header>
          <div>
            <strong>Notifications</strong>
            <span>Grouped, expandable, and privacy-aware.</span>
          </div>
          <button type="button" aria-label="Close notifications" onClick={() => setOverlay(null)}>
            ×
          </button>
        </header>
        <div className="nx-setting-row compact">
          <div>
            <strong>Hide sensitive content</strong>
            <small>Applies on lock and shade previews.</small>
          </div>
          <Toggle
            checked={hidden}
            onChange={(sensitiveNotificationsHidden) => updatePreferences({ sensitiveNotificationsHidden })}
            label="Hide sensitive notification content"
          />
        </div>
        {Object.entries(groups).map(([group, items]) => (
          <section key={group} className="nx-notification-group">
            <h3>
              {group} · {items.length}
            </h3>
            {items.map((item) => (
              <article key={item.id} className="nx-notification">
                <div>
                  <small>
                    {item.app} · {item.time}
                  </small>
                  <strong>{item.title}</strong>
                  <p>{item.sensitive && hidden ? 'Sensitive content hidden' : item.body}</p>
                </div>
                <button type="button" aria-label={`Dismiss ${item.title}`} onClick={() => dismiss(item.id)}>
                  ×
                </button>
                <div className="nx-notification-actions">
                  {(item.actions ?? []).map((a) => (
                    <button key={a} type="button" onClick={() => action(item.id, a)}>
                      {a}
                    </button>
                  ))}
                </div>
              </article>
            ))}
          </section>
        ))}
      </div>
    </div>
  );
}
