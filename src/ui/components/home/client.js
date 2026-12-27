import { useDiscovery } from "@/useDiscovery";
import DeviceList from "./DeviceList";

export default function Client() {
    const devices = useDiscovery("Client");

    return (
        <DeviceList
            title="Available Hosts"
            devices={devices}
            emptyText="Searching for hosts..."
        />
    );
}
