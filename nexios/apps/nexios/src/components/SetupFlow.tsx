import { useEffect, useState } from 'react';
import { useNexiStore } from '../system/store';
import { ProgressBar, Toggle } from './controls';

export function BootScreen() {
  const bootComplete = useNexiStore((s) => s.bootComplete);
  useEffect(() => {
    const t = setTimeout(bootComplete, 1100);
    return () => clearTimeout(t);
  }, [bootComplete]);
  return (
    <div className="nx-boot">
      <div className="nx-brand-mark">N</div>
      <div className="nx-boot-word">NexiOS</div>
      <div className="nx-boot-line" />
      <p>Mobile platform prototype · Android architecture target</p>
    </div>
  );
}

const steps = [
  {
    title: 'Welcome to NexiOS',
    body: 'A privacy-conscious Android platform concept with a phone and tablet adaptive shell.',
  },
  {
    title: 'Network and privacy',
    body: 'Connectivity controls are explicit. No analytics are enabled by default in this prototype.',
  },
  {
    title: 'Device identity',
    body: 'Name this device before pairing it with the Nexiloop ecosystem.',
  },
  {
    title: 'Nexi AI disclosure',
    body: 'The included provider is deterministic test code. Remote providers require explicit configuration and consent.',
  },
  {
    title: 'Ready',
    body: 'Finish setup to reach the lock screen. Every incomplete integration remains labelled in-product.',
  },
];

export function SetupFlow() {
  const step = useNexiStore((s) => s.setupStep);
  const advance = useNexiStore((s) => s.advanceSetup);
  const finish = useNexiStore((s) => s.finishSetup);
  const deviceName = useNexiStore((s) => s.deviceName);
  const setDeviceName = useNexiStore((s) => s.setDeviceName);
  const connectivity = useNexiStore((s) => s.connectivity);
  const toggleConnectivity = useNexiStore((s) => s.toggleConnectivity);
  const aiNetworkProcessing = useNexiStore((s) => s.aiNetworkProcessing);
  const setAiNetworkProcessing = useNexiStore((s) => s.setAiNetworkProcessing);
  const diagnostics = useNexiStore((s) => s.preferences.diagnosticsEnabled);
  const updatePreferences = useNexiStore((s) => s.updatePreferences);
  const current = steps[Math.min(step, steps.length - 1)] ?? steps[0]!;

  return (
    <div className="nx-setup">
      <div className="nx-setup-card">
        <div className="nx-brand-mark small">N</div>
        <ProgressBar value={(step / 4) * 100} label="Setup progress" />
        <h1>{current.title}</h1>
        <p>{current.body}</p>
        {step === 1 ? (
          <div className="nx-setup-options">
            <div className="nx-choice">
              <span>Wi‑Fi</span>
              <Toggle checked={connectivity.wifi} onChange={() => toggleConnectivity('wifi')} label="Wi-Fi" />
            </div>
            <div className="nx-choice">
              <span>Bluetooth</span>
              <Toggle
                checked={connectivity.bluetooth}
                onChange={() => toggleConnectivity('bluetooth')}
                label="Bluetooth"
              />
            </div>
            <div className="nx-choice">
              <span>Diagnostics</span>
              <Toggle
                checked={diagnostics}
                onChange={(diagnosticsEnabled) => updatePreferences({ diagnosticsEnabled })}
                label="Diagnostics"
              />
            </div>
          </div>
        ) : null}
        {step === 2 ? (
          <label className="nx-field">
            <span>Device name</span>
            <input value={deviceName} onChange={(e) => setDeviceName(e.target.value)} maxLength={40} />
          </label>
        ) : null}
        {step === 3 ? (
          <div className="nx-disclosure">
            <strong>Processing boundary</strong>
            <span>
              On-device test double: active now. Network AI processing: optional, off by default, and
              unavailable without a configured provider.
            </span>
            <div className="nx-choice">
              <span>Allow network AI processing</span>
              <Toggle
                checked={aiNetworkProcessing}
                onChange={setAiNetworkProcessing}
                label="Allow network AI processing"
              />
            </div>
          </div>
        ) : null}
        <div className="nx-setup-actions">
          {step < 4 ? (
            <button type="button" onClick={advance}>
              Continue
            </button>
          ) : (
            <button type="button" onClick={finish}>
              Finish setup
            </button>
          )}
          <button type="button" className="ghost" onClick={finish}>
            Skip setup
          </button>
        </div>
      </div>
    </div>
  );
}

export function LockScreen() {
  const unlock = useNexiStore((s) => s.unlock);
  const notifications = useNexiStore((s) => s.notifications);
  const hidden = useNexiStore((s) => s.preferences.sensitiveNotificationsHidden);
  const pinEnabled = useNexiStore((s) => s.pinEnabled);
  const deviceName = useNexiStore((s) => s.deviceName);
  const dynamic = useNexiStore((s) => s.dynamic);
  const [pin, setPin] = useState('');
  const [error, setError] = useState('');
  const now = new Date();
  const time = now.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
  const date = now.toLocaleDateString([], { weekday: 'long', month: 'long', day: 'numeric' });

  const submit = (value?: string) => {
    const attempt = value ?? pin;
    if (unlock(attempt)) setError('');
    else {
      setError('Incorrect PIN for this local prototype.');
      setPin('');
    }
  };

  return (
    <div className="nx-lock">
      <div className="nx-lock-top">
        <span>{deviceName}</span>
        <span>Weather unavailable offline</span>
      </div>
      <div className="nx-lock-clock">
        <strong>{time}</strong>
        <span>{date}</span>
      </div>
      <button type="button" className="nx-mini-dynamic" onClick={() => submit()}>
        <span className={`nx-activity-dot ${dynamic.running ? 'live' : ''}`} />
        <span>{dynamic.title}</span>
      </button>
      <section className="nx-lock-notifications" aria-label="Lock screen notifications">
        {notifications.slice(0, 3).map((n) => (
          <article key={n.id}>
            <strong>{n.title}</strong>
            <span>{n.sensitive && hidden ? 'Sensitive content hidden' : n.body}</span>
          </article>
        ))}
      </section>
      {pinEnabled ? (
        <div className="nx-pinpad">
          <input
            aria-label="PIN"
            inputMode="numeric"
            value={pin}
            onChange={(e) => setPin(e.target.value.replace(/\D/g, '').slice(0, 4))}
            onKeyDown={(e) => e.key === 'Enter' && submit()}
            placeholder="PIN"
          />
          {error ? <small role="alert">{error}</small> : null}
        </div>
      ) : null}
      <button type="button" className="nx-unlock" onClick={() => submit()}>
        {pinEnabled ? 'Unlock' : 'Swipe up to open'}
      </button>
    </div>
  );
}
