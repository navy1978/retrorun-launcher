"""Validate benchmark accounting and reject comparisons across process changes."""
import importlib.util
import json
from pathlib import Path
import struct
import sys
import unittest

spec = importlib.util.spec_from_file_location('benchmark_launcher', Path(__file__).resolve().parents[1]/'tools/benchmark-launcher.py')
bench = importlib.util.module_from_spec(spec)
sys.modules[spec.name] = bench
spec.loader.exec_module(bench)


def proc_sample(*, ticks=125, start=1000, uptime=10, executable='/usr/bin/retrorun-launcher', boot='boot-a'):
    fields = ['0']*22
    fields[0] = 'S'
    fields[11], fields[12] = str(ticks-25), '25'
    fields[19], fields[21] = str(start), '8192'
    return (f'123 (launcher (menu)) '+ ' '.join(fields)+f'\n{uptime}.00 35.00\n{executable}\n{boot}\n').encode()


class BenchmarkLauncherTests(unittest.TestCase):
    @staticmethod
    def journal(*records):
        return '\n'.join(json.dumps(dict(MESSAGE=message, _PID=pid, _BOOT_ID=boot,
                                        __MONOTONIC_TIMESTAMP=stamp))
                         for message, stamp, pid, boot in records).encode()

    def test_real_journal_export_timestamp_field(self):
        # Field names and value types match journalctl -o json on the target.
        raw=(b'{"__MONOTONIC_TIMESTAMP":"1000000","__REALTIME_TIMESTAMP":"1792653000000000",'
             b'"_BOOT_ID":"same-boot","_PID":"355","MESSAGE":"Game exited with status 0"}\n'
             b'{"__MONOTONIC_TIMESTAMP":"1375000","__REALTIME_TIMESTAMP":"1792653000375000",'
             b'"_BOOT_ID":"same-boot","_PID":"355","MESSAGE":"Launcher ready: section=systems view=games"}\n')
        self.assertEqual(bench.decode_game_returns(raw)['normal_return_summary_ms']['median'],375)

    def test_missing_or_invalid_marker_timestamp_is_not_reported_as_no_game_returns(self):
        for value in (None,'invalid','-1'):
            raw=self.journal(('Game exited with status 0',value,'1','a'))
            with self.assertRaises(RuntimeError):
                bench.decode_game_returns(raw)

    def test_return_pairs_use_same_process_and_boot_and_ignore_private_logs(self):
        raw=self.journal(('Game exited with status 0', '1000000', '123', 'boot-a'),
                         ('ROM=/private/game.gb', '1001000', '123', 'boot-a'),
                         ('Launcher ready: section=systems', '1200000', '456', 'boot-a'),
                         ('Launcher ready: section=systems', '1300000', '123', 'boot-b'),
                         ('Launcher ready: section=systems', '1400000', '123', 'boot-a'))
        report=bench.decode_game_returns(raw)
        self.assertEqual(len(report['game_returns']),1)
        self.assertEqual(report['normal_return_summary_ms'],dict(count=1,min=400,median=400,max=400))
        self.assertNotIn('private',json.dumps(report))

    def test_failed_incomplete_and_reversed_returns_are_not_normal_samples(self):
        raw=self.journal(('Game exec: No such file', '100', '1', 'a'),
                         ('Game exited with status 127', '101', '1', 'a'),
                         ('Launcher ready:', '200', '1', 'a'),
                         ('Game exited with status 0', '300', '1', 'a'),
                         ('Launcher ready:', '299', '1', 'a'),
                         ('Game exited with status 0', '400', '1', 'a'))
        report=bench.decode_game_returns(raw)
        self.assertIsNone(report['normal_return_summary_ms'])
        self.assertEqual(report['incomplete_or_failed_pairs'],3)

    def test_crash_returns_are_reported_separately_and_exec_failure_has_no_return(self):
        raw=self.journal(('Game terminated by signal 9', '100', '1', 'a'),
                         ('Launcher ready:', '300', '1', 'a'),
                         ('Game exited with status 0', '400', '1', 'a'),
                         ('Launcher resume exec: failed', '500', '1', 'a'))
        report=bench.decode_game_returns(raw)
        self.assertEqual(report['game_returns'][0]['exit_kind'],'signal')
        self.assertIsNone(report['normal_return_summary_ms'])
        self.assertEqual(report['incomplete_or_failed_pairs'],1)

    def test_startup_and_empty_journal_do_not_fabricate_return_timing(self):
        for raw in (b'',self.journal(('Launcher ready:', '100', '1', 'a'))):
            report=bench.decode_game_returns(raw)
            self.assertEqual(report['game_returns'],[])
            self.assertIsNone(report['normal_return_summary_ms'])

    def test_auxv_word_sizes_and_endianness(self):
        for fmt in ('<QQ', '<II', '>QQ', '>II'):
            with self.subTest(fmt=fmt):
                raw=b''.join(struct.pack(fmt,*v) for v in [(6,16384),(17,250),(0,0)])
                self.assertEqual(bench.decode_auxv(raw),(250,16384))

    def test_invalid_auxv_is_rejected(self):
        for raw in (b'',b'bad',struct.pack('<QQ',6,42)):
            with self.assertRaises(RuntimeError):bench.decode_auxv(raw)

    def test_proc_comm_parentheses_and_page_size(self):
        sample=bench.decode_sample(proc_sample(),4096)
        self.assertEqual(sample.ticks,125)
        self.assertEqual(sample.start_ticks,1000)
        self.assertEqual(sample.rss_bytes,32*1024*1024)

    def test_cpu_uses_one_core_and_remote_elapsed_time(self):
        a=bench.decode_sample(proc_sample(ticks=125,uptime=10),4096)
        b=bench.decode_sample(proc_sample(ticks=140,uptime=15),4096)
        self.assertEqual(bench.interval_result(a,b,100),
                         {'seconds':5.0,'cpu_percent_one_core':3.0,'rss_mib':32.0})

    def test_restarts_and_changed_executable_are_rejected(self):
        a=bench.decode_sample(proc_sample(),4096)
        for change in ({'start':1001},{'boot':'boot-b'},
                       {'executable':'/storage/candidate/retrorun-launcher'}):
            b=bench.decode_sample(proc_sample(ticks=140,uptime=15,**change),4096)
            with self.assertRaises(RuntimeError):bench.interval_result(a,b,100)

    def test_running_game_and_deleted_launcher_are_rejected(self):
        for exe in ('/usr/bin/retrorun','/usr/bin/retrorun-launcher-session',
                    '/usr/bin/retrorun-launcher (deleted)'):
            with self.assertRaises(RuntimeError):bench.decode_sample(proc_sample(executable=exe),4096)

    def test_missing_sample_is_rejected(self):
        with self.assertRaises(RuntimeError):bench.decode_sample(b'partial\n',4096)

    def test_nonpositive_time_and_reversed_counters_are_rejected(self):
        a=bench.decode_sample(proc_sample(),4096)
        for raw in (proc_sample(),proc_sample(ticks=124,uptime=15)):
            with self.assertRaises(RuntimeError):bench.interval_result(a,bench.decode_sample(raw,4096),100)

    def test_context_omits_unrelated_os_fields_and_marks_timing_limits(self):
        raw=b'\n__RR_CONTEXT_os__\nNAME="RetroRunOS"\nVERSION="0.1.0-alpha5"\nEXTRA="not-for-report"\n\n__RR_CONTEXT_model__\nRG351MP\0\n\n__RR_CONTEXT_systemd_time__\n7.195s\n'
        context=bench.decode_context(raw)
        self.assertEqual(context['os'],{'name':'RetroRunOS','version':'0.1.0-alpha5'})
        self.assertEqual(context['model'],'RG351MP')
        self.assertIn('exclude firmware/U-Boot',context['timing_scope'])
        self.assertIn('not the first presented frame',context['timing_scope'])

    def test_missing_context_and_smaps_are_not_reported_as_zero(self):
        self.assertIsNone(bench.decode_context(b'\n__RR_CONTEXT_governor__\n')['governor'])
        self.assertIsNone(bench.decode_memory(b''))

    def test_present_marker_is_distinct_from_renderer_creation(self):
        context=bench.decode_context(b'\n__RR_CONTEXT_first_display_proxy__\n[1.00] Display ready: KMSDRM\n'
            b'\n__RR_CONTEXT_first_present_proxy__\n[1.32] Launcher ready: section=systems view=systems visible_systems=6 initialize_to_present_ms=300\n')
        self.assertIn('[1.00]',context['first_display_proxy'])
        self.assertIn('[1.32]',context['first_present_proxy'])
        self.assertIn('not physical pixel visibility',context['timing_scope'])
        self.assertIsNone(bench.decode_context(b'\n__RR_CONTEXT_first_present_proxy__\n')['first_present_proxy'])

    def test_pss_is_independent_from_rss(self):
        memory=bench.decode_memory(b'Rss: 32768\nPss: 8192\nPrivate_Dirty: 4096\nSwap: 0\n')
        self.assertEqual(memory['rss_mib'],32)
        self.assertEqual(memory['pss_mib'],8)
        self.assertEqual(memory['private_dirty_mib'],4)


if __name__=='__main__':unittest.main()
