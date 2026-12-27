import type {TurboModule, CodegenTypes} from 'react-native';
import {TurboModuleRegistry} from 'react-native';

export type Device = {id: string; name: string; host: string; port: number};
export type LostDevice = {id: string};

export interface Spec extends TurboModule {
  start(displayName: string): void;
  stop(): void;
  readonly onDeviceFound: CodegenTypes.EventEmitter<Device>;
  readonly onDeviceLost: CodegenTypes.EventEmitter<LostDevice>;
}

export default TurboModuleRegistry.getEnforcing<Spec>('NativeDiscovery');