#!/usr/bin/env python3
"""Measure a remote Linux launcher's CPU (100% = one core) and RSS.

Run from the development host; no Python or benchmark daemon on the handheld.
Keep the selected screen and user input unchanged throughout the measurement.
Optional context/boot and PSS queries run outside the timed CPU samples.
"""
import argparse
import json
import math
import os
import re
import struct
import statistics
import subprocess
import time
from dataclasses import dataclass


def decode_auxv(raw):
    """Read AT_CLKTCK/AT_PAGESZ without assuming word size or endianness."""
    for fmt in ('<QQ', '<II', '>QQ', '>II'):
        if not raw or len(raw) % struct.calcsize(fmt):
            continue
        values = dict(struct.iter_unpack(fmt, raw))
        if values.get(6) in (4096, 16384, 65536) and 0 < values.get(17, 0) < 100000:
            return values[17], values[6]
    raise RuntimeError('Cannot decode process auxiliary vector')


@dataclass(frozen=True)
class Sample:
    uptime: float
    ticks: int
    start_ticks: int
    rss_bytes: int
    executable: str
    boot_id: str


def decode_sample(raw, page_size):
    lines = raw.decode().splitlines()
    if len(lines) != 4:
        raise RuntimeError('Incomplete procfs sample; process may have exited')
    # comm may contain spaces and parentheses. Fields after its final ')' start at 3.
    fields = lines[0].rsplit(')', 1)[1].split()
    sample = Sample(float(lines[1].split()[0]), int(fields[11])+int(fields[12]),
                    int(fields[19]), int(fields[21])*page_size, lines[2], lines[3])
    if os.path.basename(sample.executable) != 'retrorun-launcher' or not sample.boot_id:
        raise RuntimeError('Launcher is not the active executable; discard this measurement')
    return sample


def interval_result(previous, current, clock_ticks):
    if (current.start_ticks, current.executable, current.boot_id) != (
            previous.start_ticks, previous.executable, previous.boot_id):
        raise RuntimeError('Launcher or console restarted: discard this comparison')
    duration = current.uptime-previous.uptime
    if duration <= 0 or current.ticks < previous.ticks:
        raise RuntimeError('Invalid process counters or sample interval')
    return {'seconds': round(duration, 2),
            'cpu_percent_one_core': round(100*(current.ticks-previous.ticks)/clock_ticks/duration, 2),
            'rss_mib': round(current.rss_bytes/1024/1024, 2)}


# Fixed commands only. No credentials, network names, addresses or user config.
CONTEXT_COMMAND = r'''
printf '\n__RR_CONTEXT_os__\n'
cat /etc/os-release 2>/dev/null
printf '\n__RR_CONTEXT_model__\n'
cat /proc/device-tree/model 2>/dev/null
printf '\n__RR_CONTEXT_kernel__\n'
cat /proc/sys/kernel/osrelease
printf '\n__RR_CONTEXT_governor__\n'
cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null
printf '\n__RR_CONTEXT_frequency_limits_khz__\n'
cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_min_freq /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq 2>/dev/null
printf '\n__RR_CONTEXT_systemd_time__\n'
systemd-analyze time 2>/dev/null || :
printf '\n__RR_CONTEXT_critical_chain__\n'
systemd-analyze critical-chain retrorun-launcher.service 2>/dev/null || :
printf '\n__RR_CONTEXT_first_display_proxy__\n'
journalctl -b -u retrorun-launcher --no-pager -o short-monotonic 2>/dev/null | awk '/Display ready:/ {print; exit}'
printf '\n__RR_CONTEXT_first_present_proxy__\n'
journalctl -b -u retrorun-launcher --no-pager -o short-monotonic 2>/dev/null | awk '/Launcher ready:/ {print; exit}'
'''


def decode_context(raw):
    sections = re.split(r'\n__RR_CONTEXT_([a-z_]+)__\n', raw.decode().replace('\0', ''))
    context = {sections[i]: sections[i+1].strip() or None for i in range(1, len(sections), 2)}
    # Collect only product identity, not all arbitrary OS release fields.
    release = {}
    for line in (context.pop('os', None) or '').splitlines():
        key, separator, value = line.partition('=')
        if separator and key in ('NAME', 'VERSION', 'BUILD_ID', 'BUILD_DATE'):
            release[key.lower()] = value.strip('"')
    context['os'] = release
    context['timing_scope'] = ('systemd times exclude firmware/U-Boot; Display ready is an early '
                               'renderer proxy, not the first presented frame or usable UI. '
                               'Launcher ready follows the first complete SDL present/handoff attempt; '
                               'it is a software proxy, not physical pixel visibility or power-on timing')
    return context


def decode_memory(raw):
    values = {}
    for line in raw.decode().splitlines():
        key, value = line.split()
        if key in ('Rss:', 'Pss:', 'Private_Clean:', 'Private_Dirty:', 'Swap:'):
            values[key.rstrip(':').lower()+'_mib'] = round(int(value)/1024, 2)
    return values or None


def decode_game_returns(raw):
    """Pair existing journal markers within one boot/process; never retain ROM paths.

    Journal reception times are proxies. In particular, normal-exit stdout is
    flushed by the supervisor before exec, not at the exact instant of game exit.
    """
    pending, failed, samples = {}, set(), []
    incomplete = 0
    for line in raw.decode().splitlines():
        if not line.strip():
            continue
        record = json.loads(line)
        message = record.get('MESSAGE')
        pid, boot = record.get('_PID'), record.get('_BOOT_ID')
        stamp = record.get('__MONOTONIC_TIMESTAMP')
        if not isinstance(message, str) or not isinstance(pid, str) or not pid.isdigit() or not boot:
            continue
        timing_marker = message.startswith(('Game exited with status ', 'Game terminated by signal ', 'Launcher ready:'))
        try:
            timestamp = int(stamp)
        except (ValueError, TypeError):
            if timing_marker:
                raise RuntimeError('Journal timing marker lacks __MONOTONIC_TIMESTAMP; cannot measure returns')
            continue
        if timestamp < 0:
            if timing_marker:
                raise RuntimeError('Journal timing marker has a negative monotonic timestamp')
            continue
        key = (boot, pid)
        if message.startswith(('Game exec:', 'Game working directory:', 'Game fork:', 'Game wait:')):
            failed.add(key)
        exit_marker = re.fullmatch(r'Game (exited with status|terminated by signal) (\d+)', message)
        if exit_marker:
            if key in pending:
                incomplete += 1
            pending[key] = (timestamp, exit_marker[1], int(exit_marker[2]))
        elif message.startswith('Launcher ready:'):
            previous = pending.pop(key, None)
            if previous is not None:
                if key in failed or timestamp < previous[0]:
                    incomplete += 1
                else:
                    samples.append({'pid': int(pid), 'boot_id': boot,
                                    'exit_kind': 'status' if previous[1] == 'exited with status' else 'signal',
                                    'exit_value': previous[2],
                                    'journal_exit_to_ready_ms': (timestamp-previous[0])/1000})
            failed.discard(key)
        elif message.startswith('Launcher resume exec:'):
            incomplete += int(pending.pop(key, None) is not None)
            failed.discard(key)
    normal = [sample['journal_exit_to_ready_ms'] for sample in samples
              if sample['exit_kind'] == 'status' and sample['exit_value'] == 0]
    return {'game_returns': samples, 'incomplete_or_failed_pairs': incomplete+len(pending),
            'normal_return_summary_ms': None if not normal else {
                'count': len(normal), 'min': min(normal), 'median': statistics.median(normal), 'max': max(normal)},
            'timing_scope': 'Journal exit-message reception to first-present message reception; '
                            'includes GUI initialization/restored view. Excludes button-to-emulator-exit latency; '
                            'not physical pixel visibility. No complete pair means no measurement.'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('host', help='SSH destination, e.g. root@192.168.0.103')
    parser.add_argument('--identity')
    parser.add_argument('--known-hosts')
    parser.add_argument('--interval', type=float, default=10)
    parser.add_argument('--samples', type=int, default=3)
    parser.add_argument('--label', default='unspecified screen')
    parser.add_argument('--context', action='store_true', help='Collect hardware/OS/boot context once before sampling')
    parser.add_argument('--memory', action='store_true', help='Collect optional PSS/private memory once after sampling')
    parser.add_argument('--game-returns', action='store_true', help='Report completed exit-to-first-present journal pairs instead of CPU sampling')
    parser.add_argument('--journal-lines', type=int, default=2000, help='Bounded current-boot journal tail for --game-returns (1–10000)')
    args = parser.parse_args()
    if not math.isfinite(args.interval) or args.interval <= 0 or args.samples <= 0 or args.host.startswith('-'):
        parser.error('host must be an SSH destination; interval and samples must be positive and finite')
    if not 1 <= args.journal_lines <= 10000:
        parser.error('journal-lines must be between 1 and 10000')
    ssh = ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=4', '-o', 'LogLevel=ERROR',
           '-o', 'ServerAliveInterval=3', '-o', 'ServerAliveCountMax=2']
    if args.identity:
        ssh += ['-i', args.identity]
    if args.known_hosts:
        ssh += ['-o', 'StrictHostKeyChecking=yes', '-o', 'UserKnownHostsFile='+args.known_hosts]
    ssh += [args.host]

    def remote(command):
        return subprocess.check_output(ssh+[command], timeout=20)

    if args.game_returns:
        raw = remote('journalctl -b -u retrorun-launcher.service --no-pager -o json -n '+str(args.journal_lines))
        print(json.dumps(decode_game_returns(raw)))
        return

    pids = remote('pidof retrorun-launcher').decode().split()
    if len(pids) != 1 or not pids[0].isdigit():
        raise RuntimeError('Expected exactly one running launcher')
    pid = pids[0]
    clock_ticks, page_size = decode_auxv(remote('cat /proc/'+pid+'/auxv'))
    context = decode_context(remote(CONTEXT_COMMAND)) if args.context else None

    def sample():
        return decode_sample(remote('cat /proc/'+pid+'/stat /proc/uptime; '
                                    'readlink /proc/'+pid+'/exe; '
                                    'cat /proc/sys/kernel/random/boot_id'), page_size)

    previous = sample()
    header = {'label': args.label, 'pid': int(pid), 'clock_ticks': clock_ticks,
              'page_size': page_size, 'cpu_units': '100% = one core', 'boot_id': previous.boot_id}
    if context is not None:
        header['context'] = context
    print(json.dumps(header), flush=True)
    for _ in range(args.samples):
        time.sleep(args.interval)
        current = sample()
        print(json.dumps(interval_result(previous, current, clock_ticks)), flush=True)
        previous = current
    if args.memory:
        raw = remote("awk '/^(Rss|Pss|Private_Clean|Private_Dirty|Swap):/ {v[$1]+=$2} "
                     "END {for (key in v) print key, v[key]}' /proc/"+pid+"/smaps 2>/dev/null || :")
        interval_result(previous, sample(), clock_ticks)  # Reject an exec/restart during the memory query.
        print(json.dumps({'memory_snapshot': decode_memory(raw),
                          'memory_scope': 'procfs process mappings; excludes unaccounted GPU/driver buffers'}), flush=True)


if __name__ == '__main__':
    main()
