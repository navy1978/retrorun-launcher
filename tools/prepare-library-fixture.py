#!/usr/bin/env python3
"""Create an explicitly synthetic ROM/metadata archive; no real game content."""
import argparse
import io
from pathlib import Path
import tarfile
import xml.etree.ElementTree as ET


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--count', type=int, default=10000)
    args = parser.parse_args()
    if not 1 <= args.count <= 100000:
        parser.error('count must be between 1 and 100000')
    root = ET.Element('gameList')
    with args.output.open('xb') as output, tarfile.open(fileobj=output, mode='w:gz') as archive:
        def add(name, data):
            info = tarfile.TarInfo(name)
            info.size = len(data)
            info.mode = 0o644
            archive.addfile(info, io.BytesIO(data))
        add('.retrorun-synthetic-library', f'Synthetic fixture: {args.count} empty ROM files\n'.encode())
        for index in range(args.count):
            filename = f'synthetic-{index:05d}.gb'
            add('roms/'+filename, b'')
            game = ET.SubElement(root, 'game')
            values = {
                'path': './'+filename,
                'name': f'[TEST] Portable Puzzle Adventure {index:05d}',
                'desc': 'SYNTHETIC TEST METADATA. Explore a portable puzzle adventure with increasingly '
                        'challenging stages. Plan each move, discover new routes and collect bonus items. '
                        'Short sessions reward careful timing and strategy. No playable game is contained in this file.',
                'developer': f'Synthetic Studio {index % 30:02d}',
                'publisher': 'Synthetic Test Publishing',
                'genre': ['Puzzle', 'Platform', 'Adventure', 'Action'][index % 4],
                'releasedate': str(1989+index % 10),
                'players': '1-2', 'rating': '0.8', 'playcount': str(index % 100),
                'favorite': 'true' if index % 20 == 0 else 'false',
            }
            for name, value in values.items():
                ET.SubElement(game, name).text = value
        add('roms/gamelist.xml', ET.tostring(root, encoding='utf-8', xml_declaration=True))
    print(f'Created {args.count} empty test ROMs: {args.output}')


if __name__ == '__main__':
    main()
