import { useDiscovery } from '@/useDiscovery';
import DeviceList from './DeviceList';
import Transfer from '../../../../specs/NativeTransfer';
import { pick } from '@react-native-documents/picker';

async function sendTo(device) {
  try {
    const [file] = await pick(); // from '@react-native-documents/picker'
    Transfer.sendOffer(device.host, device.port, file.name ?? 'file', file.size ?? 0);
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
