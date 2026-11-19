"""Exercise the real supervisor across process replacement, failures and stop."""
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time
import unittest

HELPER = str(Path(sys.argv.pop(1)).resolve())


class SessionRunnerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="retrorun session ")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name).resolve()
        self.report = self.root / "resume.json"
        self.game_report = self.root / "game.json"
        self.launcher = self.script("fake launcher", """
import json, os, sys
from pathlib import Path
Path(os.environ['RESUME_REPORT']).write_text(json.dumps(dict(pid=os.getpid(), args=sys.argv[1:], cwd=os.getcwd())))
sys.exit(23)
""")
        self.game = self.script("fake game", """
import json, os, signal, sys, time
from pathlib import Path
Path(os.environ['GAME_REPORT']).write_text(json.dumps(dict(parent=os.getppid(), args=sys.argv[1:], cwd=os.getcwd())))
if sys.argv[1] == 'signal': os.kill(os.getpid(), signal.SIGKILL)
if sys.argv[1] == 'wait': time.sleep(30)
sys.exit(int(sys.argv[1]))
""")
        self.env = dict(os.environ, RESUME_REPORT=str(self.report), GAME_REPORT=str(self.game_report))
        self.config = str(self.root / "systems $(never-run).cfg")
        self.rom = str(self.root / "Tetris ' & $().gb")

    def script(self, name, source):
        path = self.root / name
        path.write_text("#!" + sys.executable + "\n" + source)
        path.chmod(0o700)
        return str(path)

    def command(self, mode="0", cwd=None, game=None, launcher=None):
        return [HELPER, launcher or self.launcher, self.config, "gb", self.rom, "",
                str(cwd or self.root), game or self.game, mode, "space and\nnewline", "--literal"]

    @staticmethod
    def error_args(mode='0',failed=False):
        return ['--game-error','127'] if failed else ['--game-error',mode] if mode in ('126','127') else ['--game-error','-9'] if mode=='signal' else ['--game-error','1'] if mode!='0' else []

    def test_native_ports_resume_section(self):
        p=subprocess.run([HELPER,'--resume-section','ports',*self.command()[1:]],env=self.env,capture_output=True,timeout=10)
        self.assertEqual(p.returncode,23,p.stderr)
        self.assertIn('ports',json.loads(self.report.read_text())['args'])

    def test_retrorun_exit_codes_are_preserved(self):
        import shutil
        runtime=self.root/'retrorun-go2';shutil.copy2(self.game,runtime)
        for code in (64,65,66,67,68,69,70,71,72,73,74,75,76):
            p=subprocess.run(self.command(str(code),game=str(runtime)),env=self.env,capture_output=True,timeout=10)
            self.assertEqual(p.returncode,23,p.stderr)
            args=json.loads(self.report.read_text())['args'];self.assertEqual(args[-2:],['--game-error',str(code)])

    def test_test_suite_receipts_and_resume(self):
        import xml.etree.ElementTree as ET
        receipt = self.root / 'execution.xml'
        for mode, launched, code, sig in [('0', '1', '0', '0'), ('7', '1', '7', '0'), ('signal', '1', '-1', '9')]:
            cmd = self.command(mode)
            cmd[1:1] = ['--resume-section', 'tests', '--test-result', str(receipt)]
            result = subprocess.run(cmd, env=self.env, capture_output=True, timeout=10)
            self.assertEqual(result.returncode, 23)
            data = ET.parse(receipt).getroot().attrib
            self.assertEqual((data['launched'], data['exit'], data['signal']), (launched, code, sig))
            self.assertLess(int(data['milliseconds']), 5000)
            self.assertIn('tests', json.loads(self.report.read_text())['args'])
            self.assertFalse(Path(str(receipt)+'.part').exists())
        cmd = self.command(game=str(self.root / 'missing'))
        cmd[1:1] = ['--resume-section', 'tests', '--test-result', str(receipt)]
        subprocess.run(cmd, env=self.env, capture_output=True, timeout=10)
        self.assertEqual(ET.parse(receipt).getroot().get('launched'), '0')

    def test_status_signal_arguments_and_same_pid_resume(self):
        for mode in ["0", "7", "signal"]:
            with self.subTest(mode=mode):
                with subprocess.Popen(self.command(mode), env=self.env,
                                      stdout=subprocess.PIPE, stderr=subprocess.PIPE) as p:
                    out, err = p.communicate(timeout=10)
                self.assertEqual(p.returncode, 23, (out, err))
                resumed = json.loads(self.report.read_text())
                game = json.loads(self.game_report.read_text())
                self.assertEqual(resumed['pid'], p.pid)
                self.assertEqual(game['parent'], p.pid)
                self.assertEqual(resumed['args'], [self.config, '--resume', 'gb', self.rom]+self.error_args(mode))
                self.assertEqual(game['args'], [mode, 'space and\nnewline', '--literal'])
                self.assertEqual(game['cwd'], str(self.root))
                self.assertEqual(resumed['cwd'], os.getcwd())
                self.assertIn(b'signal 9' if mode == 'signal' else ('status ' + mode).encode(), out + err)

    def test_launch_failure_still_resumes(self):
        for kwargs in [dict(cwd=self.root / 'missing'), dict(game=str(self.root / 'missing'))]:
            with self.subTest(kwargs=kwargs):
                p = subprocess.run(self.command(**kwargs), env=self.env, capture_output=True, timeout=10)
                self.assertEqual(p.returncode, 23)
                self.assertTrue(self.report.exists())
                self.report.unlink()

    def test_checkpoint_path_survives_game_session(self):
        command = self.command()
        command[5] = str(self.root / 'selection checkpoint')
        p = subprocess.run(command, env=self.env, capture_output=True, timeout=10)
        self.assertEqual(p.returncode, 23)
        self.assertEqual(json.loads(self.report.read_text())['args'],
                         [self.config, '--resume', 'gb', self.rom, '--state', command[5]])

    def test_favorites_origin_survives_exit_signal_and_launch_failure(self):
        for mode in ["0", "7", "signal"]:
            for checkpoint in [False, True]:
                with self.subTest(mode=mode, checkpoint=checkpoint):
                    command = self.command(mode)
                    if checkpoint:
                        command[5] = str(self.root / "selection checkpoint")
                    command[1:1] = ['--resume-section', 'favorites']
                    p = subprocess.run(command, env=self.env, capture_output=True, timeout=10)
                    self.assertEqual(p.returncode, 23, p.stderr)
                    expected = [self.config, '--resume', 'gb', self.rom,
                                '--resume-section', 'favorites']
                    expected += self.error_args(mode)
                    if checkpoint:
                        expected += ['--state', str(self.root / 'selection checkpoint')]
                    self.assertEqual(json.loads(self.report.read_text())['args'], expected)
                    self.assertEqual(json.loads(self.game_report.read_text())['args'],
                                     [mode, 'space and\nnewline', '--literal'])
        command = self.command(game=str(self.root / 'missing'))
        command[1:1] = ['--resume-section', 'favorites']
        self.assertEqual(subprocess.run(command, env=self.env, capture_output=True).returncode, 23)
        self.assertIn('--resume-section', json.loads(self.report.read_text())['args'])

    def test_duration_helper_runs_after_real_exec_with_original_identity(self):
        report=self.root/'duration.json'
        recorder=self.script('activity recorder',"import json,sys\nfrom pathlib import Path\nPath("+repr(str(report))+").write_text(json.dumps(sys.argv[1:]))\n")
        for failed in (False,True):
            if report.exists():report.unlink()
            pending=self.root/'activity.pending';destination=self.root/'activity.xml'
            pending.write_text('staged');destination.write_text('old')
            command=self.command(game=str(self.root/'missing') if failed else None)
            command[1:1]=['--activity-duration',recorder,'123','--activity-pending',str(pending),str(destination),'--resume-section','continue']
            result=subprocess.run(command,env=self.env,capture_output=True,timeout=10)
            self.assertEqual(result.returncode,23,result.stderr)
            self.assertEqual(report.exists(),not failed)
            if not failed:
                args=json.loads(report.read_text())
                values=dict(zip(args[::2],args[1::2]))
                self.assertEqual((values['--system'],values['--rom'],values['--launched'],values['--outcome']),('gb',self.rom,'123','clean'))
                self.assertTrue(values['--seconds'].isdigit())
                self.assertIn('continue',json.loads(self.report.read_text())['args'])

    def test_activity_origin_and_commit_only_after_exec(self):
        for mode in ['0', '7', '127', 'signal']:
            for failed in [False, True]:
                with self.subTest(mode=mode, failed=failed):
                    destination = self.root / 'activity.xml'
                    pending = self.root / 'activity.pending'
                    destination.write_text('old')
                    pending.write_text('new')
                    command = self.command(mode, game=str(self.root / 'missing') if failed else None)
                    command[1:1] = ['--activity-pending', str(pending), str(destination), '--resume-section', 'activity']
                    result = subprocess.run(command, env=self.env, capture_output=True, timeout=10)
                    self.assertEqual(result.returncode, 23, result.stderr)
                    self.assertEqual(destination.read_text(), 'old' if failed else 'new')
                    self.assertFalse(pending.exists())
                    self.assertEqual(json.loads(self.report.read_text())['args'], [self.config, '--resume', 'gb', self.rom, '--resume-section', 'activity']+self.error_args(mode,failed))
        pending.write_text('unstarted')
        command = self.command(cwd=self.root / 'missing')
        command[1:1] = ['--activity-pending', str(pending), str(destination)]
        destination.write_text('old')
        self.assertEqual(subprocess.run(command, env=self.env, capture_output=True).returncode, 23)
        self.assertEqual(destination.read_text(), 'old')
        self.assertFalse(pending.exists())

    def test_invalid_origin_starts_neither_game_nor_launcher(self):
        command = self.command()
        command[1:1] = ['--resume-section', 'tools']
        self.assertEqual(subprocess.run(command, env=self.env, capture_output=True).returncode, 2)
        self.assertFalse(self.game_report.exists())
        self.assertFalse(self.report.exists())

    def test_service_stop_forwards_signal_without_restarting(self):
        with subprocess.Popen(self.command('wait'), env=self.env,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE) as p:
            try:
                deadline = time.monotonic() + 5
                while not self.game_report.exists():
                    self.assertIsNone(p.poll())
                    self.assertLess(time.monotonic(), deadline)
                    time.sleep(.01)
                p.send_signal(signal.SIGTERM)
                p.communicate(timeout=5)
                self.assertEqual(p.returncode, 0)
                self.assertFalse(self.report.exists())
            finally:
                if p.poll() is None:
                    p.kill()
                    p.wait()

    def test_resume_exec_failure_and_invalid_arguments(self):
        p = subprocess.run(self.command(launcher=str(self.root / 'missing')),
                           env=self.env, capture_output=True, timeout=10)
        self.assertEqual(p.returncode, 127)
        self.assertIn(b'Launcher resume exec', p.stderr)
        self.assertEqual(subprocess.run([HELPER], capture_output=True).returncode, 2)


if __name__ == '__main__':
    unittest.main()
