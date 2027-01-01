/**
 * Sample React Native App
 * https://github.com/facebook/react-native
 *
 * @format
 */
import { Alert, Platform, StatusBar, StyleSheet, useColorScheme } from 'react-native';
import {
  SafeAreaProvider,
  SafeAreaView,
} from 'react-native-safe-area-context';
import Home from './screens/Home';
import { useColors } from '@/ui/theme/color';
import { useEffect, useState } from 'react';
import Transfer from '../specs/NativeTransfer';
import Discovery from '../specs/NativeDiscovery';

function App() {
  const isDarkMode = useColorScheme() === 'dark';
  const colors = useColors();

  const [port, setPort] = useState(null);

  useEffect(() => {
    const offerSub = Transfer.onOfferReceived(offer => {
      const reply = ok => Transfer.respond(offer.transferId, ok);
      Alert.alert(
        `${offer.from} wants to send`,
        `${offer.fileName} (${offer.size} Bytes)`,
        [
          { text: 'Decline', onPress: () => reply(false) },
          { text: 'Accept', onPress: () => reply(true) },
        ],
        { cancelable: false },
      );
    });
    const answerSub = Transfer.onOfferAnswered(answer => {
      Alert.alert('Transfer', answer.result);
      if (answer.result === 'completed') Discovery.scanDownloads();
    });
    setPort(Transfer.listen(Platform.constants?.Model ?? 'Phone'));
    Transfer.setDownloadDir(Discovery.getDownloadDir());
    return () => {
      offerSub.remove();
      answerSub.remove();
      Transfer.stop();
    };
  }, []);

  return (
    <SafeAreaProvider>
      <StatusBar
        barStyle={isDarkMode ? 'light-content' : 'dark-content'}
        backgroundColor={colors.background}
      />
      <SafeAreaView style={[styles.container, { backgroundColor: colors.background }]}>
        <Home port={port} />
      </SafeAreaView>
    </SafeAreaProvider>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
  },
});

export default App;
