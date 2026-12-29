import { useDiscovery } from "@/useDiscovery";
import DeviceList from "./DeviceList";

export default function Client() {
    const devices = useDiscovery("Client", { role: "client", advertise: true, discover: false });

    return (
        <DeviceList
            title="Client"
            devices={[]}
            emptyText="Visible to nearby devices..."
        />
    );
}
