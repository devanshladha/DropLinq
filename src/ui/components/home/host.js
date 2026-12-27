import { useDiscovery } from "@/useDiscovery";
import DeviceList from "./DeviceList";

export default function Host() {
    const devices = useDiscovery("Host");

    return (
        <DeviceList
            title="Discovered Devices"
            devices={devices}
            emptyText="Waiting for nearby devices..."
        />
    );
}
