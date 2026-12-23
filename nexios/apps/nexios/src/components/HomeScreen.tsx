import { useMemo, useState } from 'react';
import { APP_DEFINITIONS } from '../system/data';
import { useNexiStore } from '../system/store';
import type { AppId } from '../system/types';

function AppIcon({ app, size = 'normal' }: { app: AppId; size?: 'normal' | 'small' }) {
  const def = APP_DEFINITIONS.find((item) => item.id === app);
  const openApp = useNexiStore((s) => s.openApp);
  const openSplit = useNexiStore((s) => s.openSplitApp);
  const deviceClass = useNexiStore((s) => s.deviceClass);
  if (!def) return null;
  return (
    <button
      type="button"
      className={`nx-app-icon ${size}`}
      onClick={() => openApp(app)}
      onContextMenu={(e) => {
        e.preventDefault();
        if (deviceClass === 'tablet') openSplit(app);
      }}
      aria-label={`${def.name}. ${def.summary}`}
    >
      <span className="nx-icon-glyph">{def.glyph}</span>
      <span>{def.name}</span>
    </button>
  );
}

export function HomeScreen() {
  const drawerOpen = useNexiStore((s) => s.appDrawerOpen);
  const setOverlay = useNexiStore((s) => s.setOverlay);
  const prefs = useNexiStore((s) => s.preferences);
  const deviceClass = useNexiStore((s) => s.deviceClass);
  const [query, setQuery] = useState('');
  const apps = useMemo(
    () =>
      APP_DEFINITIONS.filter((app) =>
        `${app.name} ${app.summary}`.toLowerCase().includes(query.toLowerCase()),
      ),
    [query],
  );
  const dockApps: AppId[] = ['phone', 'direct', 'browser', 'settings'];
  const columns = deviceClass === 'tablet' ? Math.max(5, prefs.homeColumns + 2) : prefs.homeColumns;
  return (
    <div className="nx-home">
      <div className="nx-widgets">
        <section className="nx-widget large">
          <small>Nexi Brief</small>
          <strong>
            {new Date().toLocaleDateString([], { weekday: 'long', month: 'short', day: 'numeric' })}
          </strong>
          <span>Weather provider not configured; no invented forecast shown.</span>
        </section>
        <section className="nx-widget">
          <small>Privacy</small>
          <strong>Local-first</strong>
          <span>Diagnostics {prefs.diagnosticsEnabled ? 'enabled' : 'off'}</span>
        </section>
      </div>
      <div className="nx-home-grid" style={{ gridTemplateColumns: `repeat(${columns}, minmax(0, 1fr))` }}>
        {APP_DEFINITIONS.slice(0, deviceClass === 'tablet' ? 15 : 12).map((app) => (
          <AppIcon key={app.id} app={app.id} />
        ))}
      </div>
      <div className="nx-dock">
        {dockApps.map((app) => (
          <AppIcon key={app} app={app} size="small" />
        ))}
        <button
          type="button"
          className="nx-app-icon small drawer-button"
          onClick={() => setOverlay(drawerOpen ? null : 'drawer')}
          aria-expanded={drawerOpen}
        >
          <span className="nx-icon-glyph">•••</span>
          <span>Apps</span>
        </button>
      </div>
      {deviceClass === 'tablet' ? (
        <footer className="nx-tablet-taskbar">
          <span>Tablet shell</span>
          <button type="button" onClick={() => setOverlay('drawer')}>
            All apps
          </button>
          <span>Right-click an app icon to place it in split view</span>
        </footer>
      ) : null}
      {drawerOpen ? (
        <div className="nx-app-drawer" role="dialog" aria-label="Application drawer">
          <label className="nx-search">
            <span>Search apps and permitted local content</span>
            <input value={query} onChange={(e) => setQuery(e.target.value)} placeholder="Search" />
          </label>
          <div className="nx-drawer-grid">
            {apps.map((app) => (
              <AppIcon key={app.id} app={app.id} />
            ))}
          </div>
          {apps.length === 0 ? (
            <p className="nx-no-results">No matching apps or permitted local results.</p>
          ) : null}
        </div>
      ) : null}
    </div>
  );
}
