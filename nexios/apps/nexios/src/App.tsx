import type { CSSProperties } from 'react';
import '@fontsource-variable/inter';
import { BootScreen, LockScreen, SetupFlow } from './components/SetupFlow';
import { NexiShell } from './components/Shell';
import { useNexiStore } from './system/store';
import './styles.css';

export default function App() {
  const phase = useNexiStore((s) => s.phase);
  const deviceClass = useNexiStore((s) => s.deviceClass);
  const setDeviceClass = useNexiStore((s) => s.setDeviceClass);
  const reset = useNexiStore((s) => s.resetPrototype);
  const lock = useNexiStore((s) => s.lock);
  const theme = useNexiStore((s) => s.preferences.theme);
  const accent = useNexiStore((s) => s.preferences.accent);

  return (
    <main className="nx-lab" data-theme={theme} style={{ '--nx-accent': accent } as CSSProperties}>
      <header className="nx-lab-bar">
        <div>
          <strong>NexiOS</strong>
          <span>Interactive system prototype · not a bootable device image</span>
        </div>
        <div className="nx-lab-actions">
          <button
            type="button"
            className={deviceClass === 'phone' ? 'active' : ''}
            onClick={() => setDeviceClass('phone')}
          >
            Phone
          </button>
          <button
            type="button"
            className={deviceClass === 'tablet' ? 'active' : ''}
            onClick={() => setDeviceClass('tablet')}
          >
            Tablet
          </button>
          <button type="button" onClick={lock}>
            Lock
          </button>
          <button type="button" onClick={reset}>
            Reboot
          </button>
        </div>
      </header>
      <section className={`nx-device-stage ${deviceClass}`} aria-label={`NexiOS ${deviceClass} emulation`}>
        <div className="nx-device-shell">
          {phase === 'boot' ? <BootScreen /> : null}
          {phase === 'setup' ? <SetupFlow /> : null}
          {phase === 'lock' ? <LockScreen /> : null}
          {phase === 'shell' ? <NexiShell /> : null}
        </div>
      </section>
      <footer className="nx-lab-footer">
        <span>
          Evidence environment: browser-rendered prototype. AOSP system image build is blocked by workstation
          requirements documented in DEVICE_SUPPORT.md.
        </span>
      </footer>
    </main>
  );
}
