"""Exercise the actual Studio serial worker without opening a device."""
import queue
import threading
import unittest
from unittest.mock import Mock, patch

import serial
from studio import Studio


class SerialMonitorTests(unittest.TestCase):
    def test_send_receive_and_disconnect(self):
        app = Mock(busy=False, serial_thread=None, serial_stop=threading.Event(),
                   events=queue.Queue(), serial_writes=queue.Queue(maxsize=32))
        app.port.get.return_value = 'loop://'
        app.baud.get.return_value = '115200'
        stream = serial.serial_for_url('loop://', do_not_open=True, timeout=.2, write_timeout=1)
        with patch.object(serial, 'Serial', return_value=stream):
            Studio.serial_connect(app)
            self.assertEqual(app.events.get(timeout=5), ('log', 'Serial connected loop:// @ 115200'))
        try:
            with patch('studio.simpledialog.askstring', return_value='N++ loopback'):
                Studio.send_serial(app)
            self.assertEqual(app.events.get(timeout=5), ('serial', ('loop://', 'N++ loopback\n')))
        finally:
            Studio.serial_disconnect(app)
            app.serial_thread.join(timeout=5)
        self.assertFalse(app.serial_thread.is_alive())
        self.assertFalse(stream.is_open)
        self.assertEqual(app.events.get_nowait(), ('log', 'Serial disconnected'))


if __name__ == '__main__':
    unittest.main()
