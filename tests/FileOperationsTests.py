#!/usr/bin/env python3
"""Exercise actual SDL-free IPC helper against disposable storage only."""
import pathlib, tempfile, subprocess, sys, xml.etree.ElementTree as ET
service = sys.argv[1]
with tempfile.TemporaryDirectory(prefix='retrorun-files-') as temporary:
    base = pathlib.Path(temporary)
    source, target, outside = (base / name for name in ('source', 'target', 'outside'))
    for folder in (source, target, outside): folder.mkdir()
    def request(operation, path='.', ok=True, **kwargs):
        args = [service, '--operation', 'files-' + operation, '--root', str(source), '--path', path]
        for key, value in kwargs.items(): args += ['--' + key.replace('_', '-'), str(value)]
        result = subprocess.run(args, capture_output=True, timeout=15)
        reply = ET.fromstring(result.stdout)
        assert (result.returncode == 0) == ok, (args, result.stdout, result.stderr)
        assert bool(reply.get('error')) != ok, result.stdout
        return reply
    payload = bytes(range(256)) * 65536
    (source/'game.bin').write_bytes(payload)
    request('mkdir', 'folder')
    request('create', 'folder/empty.txt')
    request('create', 'folder/empty.txt', ok=False)
    assert request('stat', 'game.bin').get('bytes') == str(len(payload))
    assert request('size', 'folder').get('bytes') == '0'
    request('copy', 'game.bin', target_root=target, destination='game.bin')
    assert (target/'game.bin').read_bytes() == payload
    (target/'game.bin').write_bytes(b'old')
    request('copy', 'game.bin', ok=False, target_root=target, destination='game.bin')
    assert (target/'game.bin').read_bytes() == b'old'
    request('copy', 'game.bin', target_root=target, destination='game.bin', overwrite='true')
    assert (target/'game.bin').read_bytes() == payload
    request('copy', 'game.bin', ok=False, destination='game.bin', overwrite='true')
    request('rename', 'folder/empty.txt', destination='folder/renamed.txt')
    request('rename', 'folder', destination='renamed-folder')
    request('delete', 'renamed-folder', ok=False)
    request('delete', 'renamed-folder/renamed.txt')
    request('delete', 'renamed-folder')
    (source/'existing.txt').write_text('keep')
    request('rename', 'game.bin', ok=False, destination='existing.txt')
    assert (source/'existing.txt').read_text() == 'keep'
    (outside/'secret.txt').write_text('outside')
    (source/'link').symlink_to(outside, target_is_directory=True)
    (source/'linked.txt').symlink_to(outside/'secret.txt')
    request('list', '../outside', ok=False)
    request('text', 'link/secret.txt', ok=False)
    request('delete', 'linked.txt', ok=False)
    request('copy', 'game.bin', ok=False, destination='link/secret.txt', overwrite='true')
    request('copy', 'game.bin', ok=False, target_root=target, destination='../outside/secret.txt')
    (target/'linked.txt').symlink_to(outside/'secret.txt')
    request('copy', 'game.bin', ok=False, target_root=target, destination='linked.txt', overwrite='true')
    assert (outside/'secret.txt').read_text() == 'outside'
    # Non-empty directories require explicit recursive consent. Descendant links
    # are removed as links, never followed outside the selected directory.
    request('mkdir', 'delete-tree')
    request('mkdir', 'delete-tree/nested')
    (source/'delete-tree/nested/data.bin').write_bytes(b'owned test content')
    (source/'delete-tree/.hidden').write_text('hidden content')
    (source/'delete-tree/nested/outside-link').symlink_to(outside,target_is_directory=True)
    (source/'delete-tree/broken-link').symlink_to(outside/'not-present')
    request('delete','delete-tree',ok=False)
    assert (source/'delete-tree/nested/data.bin').is_file()
    request('delete','delete-tree',recursive='true')
    assert not (source/'delete-tree').exists()
    assert (outside/'secret.txt').read_text()=='outside'
    request('delete','.',ok=False,recursive='true')
    request('delete','../outside',ok=False,recursive='true')
    assert source.is_dir() and (outside/'secret.txt').is_file()
    # Complete directory transfers retain nested files, hidden entries and empty folders.
    (source/'tree/deep/empty').mkdir(parents=True)
    (source/'tree/deep/data').write_bytes(payload)
    (source/'tree/.hidden').write_text('hidden')
    request('copy','tree',target_root=target,destination='copied-tree')
    assert (target/'copied-tree/deep/data').read_bytes()==payload
    assert (target/'copied-tree/deep/empty').is_dir()
    request('move','tree',target_root=target,destination='moved-tree')
    assert not (source/'tree').exists()
    assert (target/'moved-tree/.hidden').read_text()=='hidden'
    (source/'self/nested').mkdir(parents=True)
    request('move','self',ok=False,destination='self/nested/self')
    request('copy','self',ok=False,destination='self/nested/copy')
    request('move','self',ok=False,target_root=target,destination='moved-tree',overwrite='true')
    assert (source/'self/nested').is_dir() and (target/'moved-tree/deep/data').read_bytes()==payload
    (source/'bad-copy').mkdir();(source/'bad-copy/link').symlink_to(outside)
    request('copy','bad-copy',ok=False,target_root=target,destination='bad-copy')
    assert not (target/'bad-copy').exists() and not list(target.glob('.retrorun-copy-*'))
    names = [entry.get('name') for entry in request('list').findall('entry')]
    assert 'link' not in names and 'linked.txt' not in names
    (source/'note.txt').write_text('Hello\nWorld\n', encoding='utf-8')
    assert request('text', 'note.txt').findtext('text') == 'Hello\nWorld\n'
    request('text', 'game.bin', ok=False)
    (source/'large.txt').write_text('a' * 200000)
    assert request('text', 'large.txt').get('partial') == 'true'
    request('move', 'note.txt', target_root=target, destination='note.txt')
    assert not (source/'note.txt').exists() and (target/'note.txt').read_text() == 'Hello\nWorld\n'
    assert request('size').get('partial') == 'false'
    assert not list(target.glob('.retrorun-copy-*'))
print('File operations: copy/move/rename/delete/create, bounds, text limits and overwrite isolation passed')
