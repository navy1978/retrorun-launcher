#!/usr/bin/env python3
"""Measure a remote Linux launcher's CPU (100% = one core) and RSS.

Run from the development host; no Python or benchmark daemon on the handheld.
Keep the selected screen and user input unchanged during each sample.
"""
import argparse
import json
import struct
import subprocess
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('host', help='SSH destination, e.g. root@192.168.0.103')
    parser.add_argument('--identity')
    parser.add_argument('--known-hosts')
    parser.add_argument('--interval', type=float, default=10)
    parser.add_argument('--samples', type=int, default=3)
    parser.add_argument('--label', default='unspecified screen')
    args = parser.parse_args()
    if args.interval <= 0 or args.samples <= 0:
        parser.error('interval and samples must be positive')
    ssh = ['ssh', '-o', 'BatchMode=yes', '-o', 'ConnectTimeout=4', '-o', 'LogLevel=ERROR']
    if args.identity:
        ssh += ['-i', args.identity]
    if args.known_hosts:
        ssh += ['-o', 'StrictHostKeyChecking=yes', '-o', 'UserKnownHostsFile='+args.known_hosts]
    ssh += [args.host]

    def remote(command):
        return subprocess.check_output(ssh+[command], timeout=10)

    pids = remote('pidof retrorun-launcher').decode().split()
    if len(pids) != 1 or not pids[0].isdigit():
        raise RuntimeError('Expected exactly one running launcher')
    pid = pids[0]
    # AT_CLKTCK / AT_PAGESZ, no assumption about kernel tick or page size.
    raw = remote('cat /proc/'+pid+'/auxv')
    values = None
    for fmt in ('<QQ', '<II', '>QQ', '>II'):
        if len(raw) % struct.calcsize(fmt):
            continue
        candidate = dict(struct.iter_unpack(fmt, raw))
        if candidate.get(6) in (4096, 16384, 65536) and 0 < candidate.get(17, 0) < 100000:
            values = candidate
            break
    if values is None:
        raise RuntimeError('Cannot decode process auxiliary vector')

    def sample():
        lines = remote('cat /proc/'+pid+'/stat /proc/uptime').decode().splitlines()
        fields = lines[0].rsplit(')', 1)[1].split()
        return (float(lines[1].split()[0]), int(fields[11])+int(fields[12]),
                int(fields[19]), int(fields[21])*values[6])

    previous = sample()
    print(json.dumps({'label': args.label, 'pid': int(pid), 'clock_ticks': values[17],
                      'cpu_units': '100% = one core'}), flush=True)
    for _ in range(args.samples):
        time.sleep(args.interval)
        current = sample()
        if current[2] != previous[2]:
            raise RuntimeError('Launcher restarted: discard this comparison')
        duration = current[0]-previous[0]
        print(json.dumps({'seconds': round(duration, 2),
                          'cpu_percent_one_core': round(100*(current[1]-previous[1])/values[17]/duration, 2),
                          'rss_mib': round(current[3]/1024/1024, 2)}), flush=True)
        previous = current


if __name__ == '__main__':
    main()
