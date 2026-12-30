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
import React, {useEffect} from 'react';
import Transfer from '../specs/NativeTransfer';

function App() {
  const isDarkMode = useColorScheme() === 'dark';
  const colors = useColors();

  useEffect(() => {
    const sub = Transfer.onOfferReceived(offer => {
      console.log('offer', offer);
      Transfer.respond(offer.transferId, true); // temporary auto-accept
    });
    console.log('port', Transfer.listen('phone'));
    return () => { sub.remove(); Transfer.stop(); };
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
