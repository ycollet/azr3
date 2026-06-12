#!/usr/bin/env python3
"""Generate manifest.ttl and presets.ttl for the azr3-jack LV2 bundle.

Reads the factory preset file (azr3/presets) and emits two Turtle files:
  manifest.ttl  – plugin entry + one stub entry per preset (rdfs:seeAlso)
  presets.ttl   – full pset:value data for every preset

Usage:
  gen_presets.py --presets FILE --lib-suffix SUFFIX
                 --manifest OUT --presets-ttl OUT
                 [--plugin-uri URI]
"""

import argparse
import sys

PLUGIN_URI = "http://ll-plugins.nongnu.org/lv2/azr3"

# Port symbols in index order (ports 0-62, matching azr3.ttl)
SYMBOLS = [
    "mono", "click", "bender", "shape", "perc", "percvol", "percfade",
    "vol1", "vol2", "vol3", "master",
    "s1_perc",
    "s1_db1", "s1_db2", "s1_db3", "s1_db4", "s1_db5",
    "s1_db6", "s1_db7", "s1_db8", "s1_db9",
    "s1_vibrato", "s1_vstrength", "s1_vmix",
    "s2_perc",
    "s2_db1", "s2_db2", "s2_db3", "s2_db4", "s2_db5",
    "s2_db6", "s2_db7", "s2_db8", "s2_db9",
    "s2_vibrato", "s2_vstrength", "s2_vmix",
    "s3_perc",
    "s3_db1", "s3_db2", "s3_db3", "s3_db4", "s3_db5",
    "mrvalve", "drive", "od_set", "tone", "mix", "speakers", "speed",
    "l_slow", "l_fast", "u_slow", "u_fast",
    "belt", "spread", "complex", "pedalspeed", "splitpoint", "sustain",
    "s1_sustain", "s2_sustain", "s3_sustain",
]

assert len(SYMBOLS) == 63, f"Expected 63 symbols, got {len(SYMBOLS)}"


def ttl_str(s):
    return s.replace('\\', '\\\\').replace('"', '\\"')


def parse_presets(path):
    """Return list of (index, [63 floats], display_name)."""
    presets = []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            parts = line.split()
            if len(parts) < 65:
                continue
            idx = int(parts[0])
            values = [float(v) for v in parts[1:64]]
            raw_name = ' '.join(parts[64:])
            # "SPLIT" is a layout flag in the native format, not part of the name
            display_name = raw_name.replace(' SPLIT', '').strip()
            presets.append((idx, values, display_name))
    return presets


def write_manifest(path, plugin_uri, lib_suffix, presets):
    with open(path, 'w') as f:
        f.write('@prefix extui: <http://kxstudio.sf.net/ns/lv2ext/external-ui#> .\n')
        f.write('@prefix lv2:   <http://lv2plug.in/ns/lv2core#> .\n')
        f.write('@prefix pset:  <http://lv2plug.in/ns/ext/presets#> .\n')
        f.write('@prefix rdfs:  <http://www.w3.org/2000/01/rdf-schema#> .\n')
        f.write('@prefix ui:    <http://lv2plug.in/ns/extensions/ui#> .\n')
        f.write('\n')

        f.write(f'<{plugin_uri}>\n')
        f.write( '    a lv2:Plugin ;\n')
        f.write(f'    lv2:binary <azr3{lib_suffix}> ;\n')
        f.write( '    rdfs:seeAlso <azr3.ttl> .\n')
        f.write('\n')

        # Gtk4UI binary entry (for hosts with native Gtk4 support)
        ui_lib = f'azr3_ui{lib_suffix}'
        f.write(f'<{plugin_uri}#ui>\n')
        f.write( '    a ui:Gtk4UI ;\n')
        f.write(f'    ui:binary <{ui_lib}> ;\n')
        f.write( '    rdfs:seeAlso <azr3.ttl> .\n')
        f.write('\n')

        # ExternalUI binary entry (standalone window, supported by Carla/QTractor)
        f.write(f'<{plugin_uri}#ui_ext>\n')
        f.write( '    a extui:Widget ;\n')
        f.write(f'    ui:binary <{ui_lib}> ;\n')
        f.write( '    rdfs:seeAlso <azr3.ttl> .\n')
        f.write('\n')

        for idx, _values, name in presets:
            preset_uri = f'{plugin_uri}#preset_{idx:02d}'
            f.write(f'<{preset_uri}>\n')
            f.write( '    a pset:Preset ;\n')
            f.write(f'    lv2:appliesTo <{plugin_uri}> ;\n')
            f.write(f'    rdfs:label "{ttl_str(name)}" ;\n')
            f.write( '    rdfs:seeAlso <presets.ttl> .\n')
            f.write('\n')


def write_presets_ttl(path, plugin_uri, presets):
    with open(path, 'w') as f:
        f.write('@prefix lv2:  <http://lv2plug.in/ns/lv2core#> .\n')
        f.write('@prefix pset: <http://lv2plug.in/ns/ext/presets#> .\n')
        f.write('@prefix rdfs: <http://www.w3.org/2000/01/rdf-schema#> .\n')
        f.write('\n')

        for idx, values, name in presets:
            preset_uri = f'{plugin_uri}#preset_{idx:02d}'
            f.write(f'<{preset_uri}>\n')
            f.write( '    a pset:Preset ;\n')
            f.write(f'    lv2:appliesTo <{plugin_uri}> ;\n')
            f.write(f'    rdfs:label "{ttl_str(name)}" ;\n')
            f.write( '    lv2:port\n')

            entries = [
                f'        [ lv2:symbol "{sym}" ; pset:value {val:.6f} ]'
                for sym, val in zip(SYMBOLS, values)
            ]
            f.write(' ,\n'.join(entries))
            f.write(' .\n\n')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--presets',     required=True, help='Path to factory presets file')
    p.add_argument('--lib-suffix',  required=True, help='Shared library suffix (.so / .dylib)')
    p.add_argument('--plugin-uri',  default=PLUGIN_URI)
    p.add_argument('--manifest',    required=True, help='Output path for manifest.ttl')
    p.add_argument('--presets-ttl', required=True, help='Output path for presets.ttl')
    args = p.parse_args()

    presets = parse_presets(args.presets)
    if not presets:
        print('ERROR: no presets parsed', file=sys.stderr)
        sys.exit(1)

    write_manifest(args.manifest, args.plugin_uri, args.lib_suffix, presets)
    write_presets_ttl(args.presets_ttl, args.plugin_uri, presets)
    print(f'Generated {args.manifest} and {args.presets_ttl} ({len(presets)} presets)')


if __name__ == '__main__':
    main()
