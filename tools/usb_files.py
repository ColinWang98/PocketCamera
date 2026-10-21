"""Read ADV media through USB serial; enter Files and leave its Wi-Fi server off."""
import argparse
import json
from pathlib import Path
import time
import zlib


class UsbFiles:
    def __init__(self, port):
        self.port = port

    def line(self, deadline):
        while time.monotonic() < deadline:
            raw = self.port.readline()
            if raw.startswith(b'PCFS '):
                line = raw.decode('utf-8').rstrip('\r\n')
                if line.startswith('PCFS ERR'):
                    raise RuntimeError(line + ' (enter Files, Wi-Fi server off, SD inserted)')
                return line
        raise TimeoutError('No USB file response; start PocketCamera and enter Files')

    def command(self, text):
        if '\n' in text or '\r' in text or '\0' in text or len(text.encode('utf-8')) > 190:
            raise ValueError('Invalid/overlong USB command')
        self.port.write((text + '\n').encode('utf-8'))
        return time.monotonic() + 15

    def list(self, directory):
        deadline = self.command('PCFS L ' + directory)
        result = []
        while True:
            line = self.line(deadline)
            if line == 'PCFS END':
                return result
            _, kind, size, name = line.split(' ', 3)
            if kind != 'FILE' or int(size) < 0:
                raise ValueError('Invalid file listing')
            result.append({'path': name, 'size': int(size)})

    def chunk(self, path, offset):
        for attempt in range(3):
            try:
                return self._chunk(path, offset)
            except (ValueError, TimeoutError):
                if attempt == 2:
                    raise
                # Retry the same read-only offset after draining the failed response.
                time.sleep(0.25)
                self.port.reset_input_buffer()

    def _chunk(self, path, offset):
        deadline = self.command(f'PCFS R {offset} {path}')
        fields = self.line(deadline).split()
        if len(fields) != 5 or fields[:2] != ['PCFS', 'DATA']:
            raise ValueError('Invalid data header')
        count, total, crc = map(int, fields[2:])
        if count < 0 or count > 1024 or total < offset or count != min(1024, total-offset):
            raise ValueError('Invalid data size')
        data = bytearray()
        while len(data) < count and time.monotonic() < deadline:
            data.extend(self.port.read(count-len(data)))
        if len(data) != count or zlib.crc32(data) != crc:
            raise ValueError(f'USB data incomplete or CRC mismatch at offset {offset}: '
                             f'{len(data)}/{count} bytes, CRC {zlib.crc32(data):08x}/{crc:08x}')
        if self.line(deadline) != 'PCFS END':
            raise ValueError('Missing data end marker')
        return bytes(data), total

    def download(self, path, output):
        output = Path(output)
        if output.exists():
            raise FileExistsError(output)
        partial = output.with_name(output.name + '.part')
        with partial.open('xb') as target:
            offset, size = 0, None
            while True:
                data, total = self.chunk(path, offset)
                if size is not None and total != size:
                    raise ValueError('Source file changed during download')
                size = total
                target.write(data)
                offset += len(data)
                if offset == size:
                    break
        partial.rename(output)
        return offset


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port', required=True, help='ADV COM port, e.g. COM5')
    sub = parser.add_subparsers(dest='action', required=True)
    listing = sub.add_parser('list')
    listing.add_argument('directory', nargs='?', default='/DCIM', choices=['/DCIM','/Music','/Recordings','/Video'])
    get = sub.add_parser('get')
    get.add_argument('path')
    get.add_argument('output', type=Path)
    args = parser.parse_args()
    import serial
    port = serial.Serial()
    port.port, port.baudrate, port.timeout, port.write_timeout = args.port, 115200, 0.5, 2
    port.dtr, port.rts = True, False
    port.open()
    try:
        port.reset_input_buffer()
        client = UsbFiles(port)
        if args.action == 'list':
            print(json.dumps(client.list(args.directory), ensure_ascii=False, indent=2))
        else:
            print(f'Saved {client.download(args.path, args.output)} bytes to {args.output}')
    finally:
        port.close()


if __name__ == '__main__':
    main()
