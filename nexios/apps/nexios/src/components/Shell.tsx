import { APP_DEFINITIONS } from '../system/data';
import { useNexiStore } from '../system/store';
import { AppScreen } from './AppScreens';
import { HomeScreen } from './HomeScreen';
import { ControlCenter, NexiDynamic, NotificationShade, StatusBar } from './SystemSurfaces';

export function NexiShell() {
  const activeApp = useNexiStore((s) => s.activeApp);
  const splitApp = useNexiStore((s) => s.splitApp);
  const deviceClass = useNexiStore((s) => s.deviceClass);
  const prefs = useNexiStore((s) => s.preferences);
  const brightness = useNexiStore((s) => s.brightness);
  const openSplitApp = useNexiStore((s) => s.openSplitApp);
  return (
    <div
      className={`nx-screen ${deviceClass}`}
      data-theme={prefs.theme}
      data-wallpaper={prefs.wallpaper}
      data-material={prefs.reducedTransparency ? 'solid' : prefs.material}
      data-icons={prefs.iconStyle}
      data-motion={prefs.reducedMotion ? 'reduced' : 'full'}
      style={{ filter: `brightness(${0.72 + brightness / 360})`, fontSize: `${prefs.fontScale * 100}%` }}
    >
      <StatusBar />
      <NexiDynamic />
      {activeApp ? (
        <div className={`nx-open-apps ${splitApp ? 'split' : ''}`}>
          <AppScreen app={activeApp} />
          {splitApp ? <AppScreen app={splitApp} /> : null}
        </div>
      ) : (
        <HomeScreen />
      )}
      {deviceClass === 'tablet' && activeApp ? (
        <div className="nx-tablet-taskbar floating" aria-hidden="false">
          <span>Split view</span>
          {APP_DEFINITIONS.filter(
            (app) =>
              ['settings', 'connect', 'direct', 'files', 'ai', 'notes'].includes(app.id) &&
              app.id !== activeApp,
          )
            .slice(0, 5)
            .map((app) => (
              <button key={app.id} type="button" onClick={() => openSplitApp(app.id)}>
                {app.name}
              </button>
            ))}
        </div>
      ) : null}
      <NotificationShade />
      <ControlCenter />
      <div className="nx-gesture-bar" aria-hidden="true" />
    </div>
  );
}
