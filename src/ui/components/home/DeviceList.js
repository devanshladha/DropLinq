import { View, SectionList, Text, Pressable, StyleSheet } from "react-native";
import { useColors } from "@/ui/theme/color";

export default function DeviceList({ title, devices, onDevicePress, emptyText = "Searching for devices..." }) {
    const colors = useColors();

    const sections = [
        {
            title,
            data: devices,
        },
    ];

    return (
        <View style={styles.root}>
            <SectionList
                sections={sections}
                keyExtractor={(item) => item.id}
                contentContainerStyle={styles.listContent}
                renderSectionHeader={({ section }) => (
                    <Text style={[styles.sectionHeader, { color: colors.textSecondary }]}>
                        {section.title}
                    </Text>
                )}
                renderItem={({ item }) => (
                    <Pressable
                        onPress={() => onDevicePress?.(item)}
                        style={[
                            styles.card,
                            {
                                backgroundColor: colors.surfaceElevated,
                                borderColor: colors.border,
                            },
                        ]}
                    >
                        <Text style={[styles.deviceName, { color: colors.textPrimary }]}>
                            {item.name}
                        </Text>
                        <Text style={[styles.deviceMeta, { color: colors.textMuted }]}>
                            {item.host}:{item.port}
                        </Text>
                    </Pressable>
                )}
                ListEmptyComponent={
                    <View
                        style={[
                            styles.emptyCard,
                            {
                                backgroundColor: colors.surface,
                                borderColor: colors.border,
                            },
                        ]}
                    >
                        <Text style={[styles.emptyText, { color: colors.textMuted }]}>
                            {emptyText}
                        </Text>
                    </View>
                }
            />
        </View>
    );
}

const styles = StyleSheet.create({
    root: {
        flex: 1,
    },
    listContent: {
        paddingHorizontal: 16,
        paddingBottom: 24,
    },
    sectionHeader: {
        fontSize: 13,
        fontWeight: "600",
        textTransform: "uppercase",
        letterSpacing: 0.5,
        marginBottom: 8,
    },
    card: {
        borderRadius: 10,
        borderWidth: 1,
        padding: 14,
        marginBottom: 10,
    },
    deviceName: {
        fontSize: 16,
        fontWeight: "600",
    },
    deviceMeta: {
        fontSize: 13,
        marginTop: 2,
    },
    emptyCard: {
        borderRadius: 10,
        borderWidth: 1,
        padding: 20,
        alignItems: "center",
    },
    emptyText: {
        fontSize: 14,
    },
});
