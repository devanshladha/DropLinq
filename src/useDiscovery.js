import { useEffect, useState } from 'react';
import { AppState } from 'react-native';
import Discovery from '../specs/NativeDiscovery';

export function useDiscovery(displayName, { port = 0, role, advertise, discover } = {}) {
  const [devices, setDevices] = useState({});

  useEffect(() => {
    if (advertise && port == null) {
      return;
    }

    const found = Discovery.onDeviceFound(device =>
      setDevices(prev => ({ ...prev, [device.id]: device })),
    );
    const lost = Discovery.onDeviceLost(({ id }) =>
      setDevices(prev => {
        const next = { ...prev };
        delete next[id];
        return next;
      }),
    );

    const startPort = port ?? 0;

    // Only be visible while the app is on screen.
    const appState = AppState.addEventListener('change', state => {
      if (state === 'active') {
        Discovery.start(displayName, startPort, role, advertise, discover);
      } else if (state === 'background') {
        Discovery.stop();
        setDevices({});
      }
    });

    Discovery.start(displayName, startPort, role, advertise, discover);

    return () => {
      appState.remove();
      found.remove();
      lost.remove();
      Discovery.stop();
    };
  }, [displayName, port, role, advertise, discover]);

  return Object.values(devices);
}
