#!/usr/bin/env python3
"""Grant temporary, per-user access to the connected ST-LINK/V2.1 board."""
import argparse
import os
from pathlib import Path
import pwd
import shutil
import stat
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--user', default=os.environ.get('SUDO_USER') or pwd.getpwuid(os.getuid()).pw_name)
    parser.add_argument('--dry-run', action='store_true')
    parser.add_argument('--revoke', action='store_true', help='Remove this user ACL')
    parser.add_argument('--non-interactive', action='store_true', help='Fail if sudo needs a password')
    args = parser.parse_args()
    try:
        uid = pwd.getpwnam(args.user).pw_uid
        if uid == 0:
            raise RuntimeError('Specify --user with your normal Linux account.')
        boards = []
        for path in Path('/sys/bus/usb/devices').iterdir():
            if ((path / 'idVendor').exists() and (path / 'idProduct').exists()
                    and (path / 'idVendor').read_text().strip() == '0483'
                    and (path / 'idProduct').read_text().strip() == '374b'):
                boards.append(path.resolve())
        if len(boards) != 1:
            raise RuntimeError(f'Expected exactly one ST-LINK/V2.1, found {len(boards)}. Connect CN7.')
        board = boards[0]
        bus, device = (int((board / name).read_text()) for name in ('busnum', 'devnum'))
        nodes = [Path(f'/dev/bus/usb/{bus:03d}/{device:03d}')]
        nodes.extend(Path('/dev') / tty.name for tty in Path('/sys/class/tty').glob('ttyACM*')
                     if board in tty.resolve().parents)
        if len(nodes) != 2:
            raise RuntimeError('Expected one USB node and one associated virtual COM port.')
        for node in nodes:
            if not stat.S_ISCHR(node.stat().st_mode):
                raise RuntimeError(f'Not a character device: {node}')
        setfacl = shutil.which('setfacl')
        if not setfacl:
            raise RuntimeError('setfacl is missing; install the Linux acl package.')
        command = [setfacl, '-x' if args.revoke else '-m',
                   f'u:{uid}' if args.revoke else f'u:{uid}:rw', '--', *map(str, nodes)]
        if os.geteuid() != 0:
            command = ['sudo', *(['-n'] if args.non_interactive else []), *command]
        print(f'{"Remove" if args.revoke else "Grant"} user ACL for {args.user}: '
              + ', '.join(map(str, nodes)), flush=True)
        if args.dry_run:
            return 0
        subprocess.run(command, check=True)
        print('Done. No udev rules or groups changed. Device ACLs disappear on unplug.')
        return 0
    except (OSError, KeyError, RuntimeError, subprocess.CalledProcessError) as exc:
        print(f'Error: {exc}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
