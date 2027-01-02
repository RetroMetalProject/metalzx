#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (c) 2026 David Crespo Tascón
"""A file's bytes as a C array, made at build time (the launcher's icon for the file server's page).
    tools/bin2c.py apps/launcher/art/rmp-icon-web.png rmpiconweb > build/art/rmpiconweb.h
"""
import sys


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, name = sys.argv[1:]
    data = open(src, 'rb').read()
    print(f'// Made by tools/bin2c.py from {src.rsplit("/", 1)[-1]}: do not edit.\n#pragma once\n')
    print(f'static const unsigned char {name}[{len(data)}] = {{')
    for i in range(0, len(data), 24):
        print('\t' + ', '.join(f'0x{b:02x}' for b in data[i:i + 24]) + ',')
    print('};')


if __name__ == '__main__':
    main()
