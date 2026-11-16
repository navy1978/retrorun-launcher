"""Real libdbus client tested against a private ConnMan fixture; no radio changes."""
from pathlib import Path
import os,subprocess,sys,unittest
import xml.etree.ElementTree as ET
SERVICE=str(Path(sys.argv.pop(1)).resolve())
class SystemServiceTests(unittest.TestCase):
    def setUp(self):
        self.daemon=subprocess.Popen(['dbus-daemon','--session','--nofork','--print-address=1'],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        address=self.daemon.stdout.readline().strip();self.assertTrue(address)
        self.env=dict(os.environ,DBUS_SYSTEM_BUS_ADDRESS=address)
        self.server=subprocess.Popen([sys.executable,str(Path(__file__).with_name('MockConnman.py')),address],stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        self.addCleanup(self.cleanup)
        self.assertEqual(self.server.stdout.readline().strip(),'READY')
    def cleanup(self):
        for process in (self.server,self.daemon):
            process.terminate()
            try:process.wait(timeout=3)
            except subprocess.TimeoutExpired:process.kill();process.wait()
            process.stdout.close();process.stderr.close()
    def call(self,operation,*extra,password='',ok=True):
        proc=subprocess.run([SERVICE,'--operation',operation,*extra],input=password+'\n',capture_output=True,text=True,env=self.env,timeout=8)
        self.assertEqual(proc.returncode,0 if ok else 1,(proc.stdout,proc.stderr))
        self.assertNotIn('synthetic-secret',proc.stdout+proc.stderr)
        return ET.fromstring(proc.stdout)
    def test_status_and_scan_preserve_real_structured_values(self):
        root=self.call('wifi-status');self.assertEqual(root.get('powered'),'true')
        row=root.find('network');self.assertEqual(row.get('name'),'RetroRun Test & Wi-Fi')
        self.assertEqual((row.get('strength'),row.get('security'),row.get('remembered')),('73','psk','false'))
        self.assertEqual(self.call('wifi-scan').find('network').get('id'),row.get('id'))
    def test_power_control_and_scan_errors(self):
        self.assertEqual(self.call('wifi-power','--enabled','false').get('powered'),'false')
        self.assertIn('error',self.call('wifi-scan',ok=False).attrib)
        self.assertEqual(self.call('wifi-power','--enabled','true').get('powered'),'true')
    def test_agent_password_connect_disconnect_and_remembered_reconnect(self):
        path=self.call('wifi-status').find('network').get('id')
        failed=self.call('wifi-connect','--service',path,password='wrong',ok=False)
        self.assertIn('error',failed.attrib)
        connected=self.call('wifi-connect','--service',path,password='synthetic-secret').find('network')
        self.assertEqual((connected.get('state'),connected.get('remembered')),('online','true'))
        self.assertEqual(self.call('wifi-disconnect','--service',path).find('network').get('state'),'idle')
        self.assertEqual(self.call('wifi-connect','--service',path).find('network').get('state'),'online')
    def test_agent_reported_error_does_not_wait_for_connect_reply(self):
        path=self.call('wifi-status').find('network').get('id')
        failed=self.call('wifi-connect','--service',path,password='reported-only',ok=False)
        self.assertIn('Connection failed',failed.get('error',''))

    def test_missing_password_and_arbitrary_object_path_are_rejected(self):
        path=self.call('wifi-status').find('network').get('id')
        self.assertEqual(self.call('wifi-connect','--service',path,ok=False).get('error'),'Password required')
        self.assertIn('error',self.call('wifi-connect','--service','/arbitrary/path',ok=False).attrib)
if __name__=='__main__':unittest.main()
