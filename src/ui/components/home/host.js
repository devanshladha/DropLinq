import { Alert } from 'react-native';
import { useDiscovery } from '@/useDiscovery';
import DeviceList from './DeviceList';
import Transfer from '../../../../specs/NativeTransfer';
import { pick } from '@react-native-documents/picker';
import Discovery from '../../../../specs/NativeDiscovery';

async function sendTo(device) {
  try {
    const [file] = await pick(); // from '@react-native-documents/picker'
    if (file.size == null) return Alert.alert('Cannot read the file size');
    const fd = Discovery.openFile(file.uri);
    Transfer.sendOffer(device.host, device.port, file.name ?? 'file', file.size, `fd:${fd}`);
  } catch (e) {
    console.log(e); // also runs if the picker is closed
  }
}

export default function Host() {
    const devices = useDiscovery("Host", { role: "host", advertise: false, discover: true });

    return (
        <DeviceList
            title="Discovered Devices"
            devices={devices}
            onDevicePress={sendTo}
            emptyText="Waiting for nearby devices..."
        />
    );
}
