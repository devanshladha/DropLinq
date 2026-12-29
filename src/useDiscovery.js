import { useEffect, useState } from 'react';
import { AppState } from 'react-native';
import Discovery from '../specs/NativeDiscovery';

export function useDiscovery(displayName, {role, advertise, discover}) {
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
        Discovery.start(displayName, role, advertise, discover);
      } else if (state === 'background') {
        Discovery.stop();
        setDevices({});
      }
    });

    Discovery.start(displayName, role, advertise, discover);

    return () => {
      appState.remove();
      found.remove();
      lost.remove();
      Discovery.stop();
    };
  }, [displayName, role, advertise, discover]);

  return Object.values(devices);
}
