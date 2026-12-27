import { useColorScheme } from 'react-native';

export const lightColors = {
  background: '#FFFFFF',
  surface: '#FAFAFA',
  surfaceElevated: '#FFFFFF',
  surfaceMuted: '#F4F4F5',
  border: '#E4E4E7',
  borderStrong: '#D4D4D8',
  textPrimary: '#09090B',
  textSecondary: '#52525B',
  textMuted: '#71717A',
  primary: '#09090B',
  primaryText: '#FFFFFF',
  secondary: '#F4F4F5',
  secondaryText: '#09090B',
  success: '#16A34A',
  warning: '#D97706',
  danger: '#DC2626',
};

export const darkColors = {
  background: '#09090B',
  surface: '#111113',
  surfaceElevated: '#3b3b42ff',
  surfaceMuted: '#18181B',
  border: '#27272A',
  borderStrong: '#3F3F46',
  textPrimary: '#FAFAFA',
  textSecondary: '#A1A1AA',
  textMuted: '#71717A',
  primary: '#FAFAFA',
  primaryText: '#09090B',
  secondary: '#18181B',
  secondaryText: '#FAFAFA',
  success: '#22C55E',
  warning: '#F59E0B',
  danger: '#EF4444',
};

export function getColors(isDarkMode) {
  return isDarkMode ? darkColors : lightColors;
}

export function useColors() {
  const isDarkMode = useColorScheme() === 'dark';
  return isDarkMode ? darkColors : lightColors;
}

export default lightColors;
