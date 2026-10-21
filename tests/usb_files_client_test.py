import importlib.util
from pathlib import Path
import tempfile
import zlib

root = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('usb_files', root/'tools/usb_files.py')
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)

class Port:
    def __init__(self):
        self.buffer = bytearray()
        self.data = bytes(range(256))*9
        self.fault = ''
        self.requests = 0

    def reset_input_buffer(self):
        self.buffer.clear()

    def write(self, command):
        text = command.decode().strip()
        if text.startswith('PCFS L '):
            self.buffer.extend(b'boot log\nPCFS FILE 2304 /DCIM/a.jpg\nPCFS END\n')
            return len(command)
        _, _, offset, path = text.split(' ', 3)
        offset = int(offset)
        self.requests += 1
        data = self.data[offset:offset+1024]
        total = len(self.data)
        if self.fault == 'changed' and offset:
            total += 1
        crc = zlib.crc32(data) ^ (self.fault == 'crc' or (self.fault == 'once' and self.requests == 1))
        self.buffer.extend(f'PCFS DATA {len(data)} {total} {crc}\n'.encode() + data + b'\nPCFS END\n')
        return len(command)

    def read(self, count):
        count = min(count, 71, len(self.buffer))
        result = bytes(self.buffer[:count])
        del self.buffer[:count]
        return result

    def readline(self):
        end = self.buffer.find(b'\n')+1
        result = bytes(self.buffer[:end])
        del self.buffer[:end]
        return result

port = Port()
client = module.UsbFiles(port)
assert client.list('/DCIM') == [{'path':'/DCIM/a.jpg','size':2304}]
with tempfile.TemporaryDirectory(dir=root/'.cache') as folder:
    output = Path(folder)/'photo.jpg'
    assert client.download('/DCIM/a.jpg',output) == 2304
    assert output.read_bytes() == port.data
    transient=Port();transient.fault='once'
    retry_output=Path(folder)/'retried.jpg'
    assert module.UsbFiles(transient).download('/DCIM/a.jpg',retry_output)==2304
    assert retry_output.read_bytes()==transient.data and transient.requests==4
    try:
        client.download('/DCIM/a.jpg',output)
        raise AssertionError('Overwrote existing file')
    except FileExistsError:
        pass
    for fault in ['crc','changed']:
        port = Port();port.fault=fault;client=module.UsbFiles(port)
        target=Path(folder)/(fault+'.jpg')
        try:
            client.download('/DCIM/a.jpg',target)
            raise AssertionError('Accepted corrupted/changed file')
        except ValueError:
            assert not target.exists()
            if fault=='crc':assert port.requests==3
print('PASS: USB client handles fragmented binary data, validates CRC/length, detects changed files and preserves local files')
