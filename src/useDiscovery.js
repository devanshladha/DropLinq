import { useEffect, useState } from 'react';
import { AppState } from 'react-native';
import Discovery from '../specs/NativeDiscovery';

export function useDiscovery(displayName) {
  const [devices, setDevices] = useState({});

  useEffect(() => {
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

    // Only be visible while the app is on screen.
    const appState = AppState.addEventListener('change', state => {
      if (state === 'active') {
        Discovery.start(displayName);
      } else if (state === 'background') {
        Discovery.stop();
        setDevices({});
      }
    });

    Discovery.start(displayName);

    return () => {
      appState.remove();
      found.remove();
      lost.remove();
      Discovery.stop();
    };
  }, [displayName]);

  return Object.values(devices);
}
