import { useState } from "react";
import { Host, Client } from "@/ui/components/home";
import { useColors } from "@/ui/theme/color";
import { View, Pressable, Text, StyleSheet } from "react-native";

export default function Home({ port }) {
    const [state, setState] = useState("host");
    const colors = useColors();

    return (
        <View style={[style.root, { backgroundColor: colors.background }]}>
            <View
                style={[
                    style.top_nav,
                    {
                        backgroundColor: colors.surfaceMuted,
                        borderColor: colors.border,
                    },
                ]}
            >
                <Pressable
                    onPress={() => setState("host")}
                    style={[
                        style.toggle_btn,
                        state === "host" && [
                            style.toggle_btn_active,
                            {
                                backgroundColor: colors.surfaceElevated,
                                borderColor: colors.border,
                            },
                        ],
                    ]}
                >
                    <Text
                        style={[
                            style.toggle_text,
                            { color: state === "host" ? colors.textPrimary : colors.textMuted },
                        ]}
                    >
                        Send
                    </Text>
                </Pressable>
                <Pressable
                    onPress={() => setState("client")}
                    style={[
                        style.toggle_btn,
                        state === "client" && [
                            style.toggle_btn_active,
                            {
                                backgroundColor: colors.surfaceElevated,
                                borderColor: colors.border,
                            },
                        ],
                    ]}
                >
                    <Text
                        style={[
                            style.toggle_text,
                            { color: state === "client" ? colors.textPrimary : colors.textMuted },
                        ]}
                    >
                        Receive
                    </Text>
                </Pressable>
            </View>
            <View style={style.action_view}>
                {state === "host" ? <Host /> : <Client port={port} />}
            </View>
        </View>
    );
}

const style = StyleSheet.create({
    root: {
        flex: 1,
    },
    top_nav: {
        flexDirection: "row",
        borderRadius: 12,
        borderWidth: 1,
        padding: 4,
        marginHorizontal: 16,
        marginTop: 12,
        marginBottom: 12,
    },
    toggle_btn: {
        flex: 1,
        paddingVertical: 10,
        borderRadius: 9,
        alignItems: "center",
        justifyContent: "center",
    },
    toggle_btn_active: {
        borderWidth: 1,
        elevation: 1,
        shadowColor: "#000000",
        shadowOffset: { width: 0, height: 1 },
        shadowOpacity: 0.06,
        shadowRadius: 2,
    },
    toggle_text: {
        fontSize: 15,
        fontWeight: "600",
    },
    action_view: {
        flex: 1,
    },
});
