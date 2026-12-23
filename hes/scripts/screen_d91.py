"""Mirror the D90 probe to fixed GOP rows even if serial logging is silent."""
import re

def mirror(text):
    rows = {'EN':1, 'STALL':2, 'APSS':2, '%u': '3 + (Sec / 5) % 5',
            'RC':8, 'PON':9, 'SPMI':10, 'P%02u':'11 + Shown', 'END':2}
    def add(m):
        fmt, args = m.groups()
        row = rows[fmt.split()[0]]
        args = ' '.join(args.split())
        return m[0] + f'\n      HES_ROW ({row}, L"D91 {fmt}      "{args});'
    return re.sub(r'DEBUG \(\(DEBUG_ERROR, "D90 (.*?)\\n"(.*?)\)\);', add, text, flags=re.S)

def install(source, pon, template):
    c = source.read_text()
    anchor = 'STATIC\nEFI_STATUS\nAllocateWindow ('
    assert c.count(anchor) == 1
    helper = """
#define HES_ROW(Row, ...) do { CHAR16 Msg[60]; UnicodeSPrint (Msg, sizeof (Msg), __VA_ARGS__); DiagDraw (Msg, (Row)); } while (0)
"""
    c = c.replace(anchor, helper + mirror(pon) + '\n' + anchor)
    handoff = '  Print (L"DARWINBOOT: inputs validated'
    assert c.count(handoff) == 1
    c = c.replace(handoff, '  DiagDraw (L"D91 DARWINBOOT READY", 0);\n' + handoff)
    source.write_text(c)
    t = mirror(template).replace('      BOOLEAN Pet =', '      HES_ROW (0, L"D91 UEFI SEC %u    ", Sec);\n      BOOLEAN Pet =')
    assert t.count('HES_ROW') == 7 and mirror(pon).count('HES_ROW') == 7
    return t

def single_layer(source, template):
    # Keep the D91 GOP labels and suppress only the duplicate probe serial output.
    c = source.read_text()
    start = c.index('// HES SPMI v8')
    end = c.index('STATIC\nEFI_STATUS\nAllocateWindow (', start)
    log = c[start:end].replace('DEBUG ((', 'HES_HIDE ((').replace('Shown < 10','Shown < 14')
    c = c[:start] + '#define HES_HIDE(x) do {} while (0)\n' + log + c[end:]
    source.write_text(c.replace('D91 ', 'D92 '))
    return template.replace('DEBUG ((', 'HES_HIDE ((').replace('D91 ', 'D92 ')
