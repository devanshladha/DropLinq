/**
 * Sample React Native App
 * https://github.com/facebook/react-native
 *
 * @format
 */
import { StatusBar, StyleSheet, useColorScheme } from 'react-native';
import {
  SafeAreaProvider,
  SafeAreaView,
} from 'react-native-safe-area-context';
import Home from './screens/Home';
import { useColors } from '@/ui/theme/color';
import {useEffect, useState} from 'react';
import Transfer from '../specs/NativeTransfer';
import { Alert } from 'react-native';

function App() {
  const isDarkMode = useColorScheme() === 'dark';
  const colors = useColors();

  const [post, setPort] = useState()

  useEffect(() => {
    const sub = Transfer.onOfferReceived(offer => {
      const reply = ok => Transfer.respond(offer.transferId, ok);
      Alert.alert(`${offer.from} wants to send`, `${offer.fileName} (${offer.size} Bytes)`, [
        {text: 'Decline', onPress: () => reply(false)},
        {text: 'Accept', onPress: () => reply(true)},
      ], {
        cancelable: false
      });
      const answer = Transfer.onOfferAnswered(answer => {
        Alert.alert(`Transfer: `, answer.result)
      });
      setPort(Transfer.listen(Platform.constants.Model));
      return() => { offer.remove(); answer.remove(); Transfer.stop();};
    });
  }, []);

  return (
    <SafeAreaProvider>
      <StatusBar
        barStyle={isDarkMode ? 'light-content' : 'dark-content'}
        backgroundColor={colors.background}
      />
      <SafeAreaView style={[styles.container, { backgroundColor: colors.background }]}>
        <Home />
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
