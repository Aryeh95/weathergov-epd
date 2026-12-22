// Adapter for the vendored ESP Web Tools 10.5.2 bundle. Keep these imports
// in sync with esp-web-tools/install-button.js when upgrading the bundle.
import './esp-web-tools/install-dialog-ChRWE6GU.js';
import { i as usb } from './esp-web-tools/index-rScOpSrP.js';

// The USB device identifies a serial interface, not a particular display.
// Match the ESP32-S3 native port or common WCH / Silicon Labs bridges.
// A XIAO can also report Seeed's own vendor ID, depending on what it runs.
const native = [{ usbVendorId: 0x303a, usbProductId: 0x1001 }, { usbVendorId: 0x2886 }];
const wch = [0x7523, 0x7522, 0x5523, 0x55d3, 0x55d4].map((usbProductId) => ({
  usbVendorId: 0x1a86,
  usbProductId,
}));
const bridges = [...wch, { usbVendorId: 0x10c4, usbProductId: 0xea60 }];
const filters = { ee02: native, ee04: native, ee05: native, e1001: wch, e1002: wch, firebeetle: bridges };
export const webSerial =
  'serial' in navigator && !('usb' in navigator && /Android/.test(navigator.userAgent));

export function requestPort(board, all) {
  // WebUSB uses the library's supported driver list, as in the stock button.
  if (!webSerial) return usb.requestUsbSerialPort();
  if (all || !filters[board]) return navigator.serial.requestPort();
  return navigator.serial.requestPort({ filters: filters[board] });
}

export function install(port, manifest) {
  const dialog = document.createElement('ewt-install-dialog');
  dialog.port = port;
  dialog.manifestPath = manifest;
  return new Promise((resolve) => {
    dialog.addEventListener('closed', resolve, { once: true });
    document.body.appendChild(dialog);
  });
}

export async function logs(port) {
  const dialog = document.getElementById('terminal');
  const view = document.createElement('ewt-console');
  view.port = port;
  view.logger = console;
  view.allowInput = false;
  dialog.querySelector('.output').replaceChildren(view);
  const disconnected = () => {
    dialog.querySelector('small').textContent = 'Device disconnected. Close to reconnect.';
  };
  port.addEventListener?.('disconnect', disconnected);
  try {
    dialog.querySelector('small').textContent = '115200 baud · Read only · No firmware changes';
    dialog.showModal();
    await new Promise((resolve) => dialog.addEventListener('close', resolve, { once: true }));
  } finally {
    port.removeEventListener?.('disconnect', disconnected);
    await view.disconnect();
    view.remove();
  }
}
