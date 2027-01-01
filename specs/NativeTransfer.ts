import {TurboModuleRegistry, TurboModule, CodegenTypes} from 'react-native';

export interface Offer {
  transferId: string;
  from: string;
  fileName: string;
  size: number;
}

export interface Answer {
  transferId: string;
  result: string;
}

export interface Spec extends TurboModule {
  listen(deviceName: string): number;
  sendOffer(host: string, port: number, fileName: string, size: number, path: string): string;
  setDownloadDir(dir: string): void;
  respond(transferId: string, accept: boolean): void;
  stop(): void;
  readonly onOfferReceived: CodegenTypes.EventEmitter<Offer>;
  readonly onOfferAnswered: CodegenTypes.EventEmitter<Answer>;
}

export default TurboModuleRegistry.getEnforcing<Spec>('NativeTransfer');