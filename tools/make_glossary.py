"""tr/officer_names.tsv, tr/place_names.tsv and glossary/terms.tsv -> glossary/RTK4_glossary.xlsx"""
import os, openpyxl
from openpyxl.styles import Font, PatternFill, Alignment
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rd = lambda f: [l.rstrip('\n').split('\t') for l in open(f'{R}/{f}', encoding='utf-8') if l.strip()]
txt = open(f'{R}/dumps/messages.tsv', encoding='utf-8').read() + open(f'{R}/dumps/exe_strings.tsv', encoding='utf-8').read()
wb = openpyxl.Workbook(); Y = PatternFill('solid', fgColor='FFFF00'); H = PatternFill('solid', fgColor='1F2F5F')
def sheet(ws, intro, head, rows, widths):
    for t in intro: ws.append([t])
    ws['A1'].font = Font(name='Arial', size=13, bold=True); ws.append([]); ws.append(head); hr = ws.max_row
    for c in ws[hr]: c.font = Font(name='Arial', bold=True, color='FFFFFF'); c.fill = H
    for r in rows: ws.append(r)
    for i in range(2, hr): ws.cell(i, 1).font = Font(name='Arial', size=10)
    for row in ws.iter_rows(min_row=hr+1, max_col=len(head)):
        for c in row: c.font = Font(name='Arial', size=10); c.alignment = Alignment(vertical='top', wrap_text=c.column == len(head)-1 or None)
        row[-1].fill = Y
    for i, w in enumerate(widths): ws.column_dimensions[chr(65+i)].width = w
    ws.freeze_panes = f'A{hr+1}'; ws.auto_filter.ref = f'A{hr}:{chr(64+len(head))}{ws.max_row}'
ws = wb.active; ws.title = 'Terms'
sheet(ws, ['RTK IV PUK: glossary (draft for review)',
  'How to review: leave the yellow "Your change" cell empty to approve. Type a different English term there to replace mine.',
  'Example: Weapons | 発石車 | Catapult | ... | (Your change) Stone Thrower   -> I would use "Stone Thrower" everywhere.',
  'Source: RTK6 = same as in your RTK VI patch; Koei = usual term in Koei\'s English games; new = my proposal. "Short form" is only for places with a fixed width. WoF = Wall of Fire (1996).'],
  ['Category', 'Japanese', 'English (proposed)', 'Short form', 'Source', 'Notes', 'Your change'], [r + ['']*(6-len(r)) for r in rd('glossary/terms.tsv')], [12, 20, 30, 16, 9, 58, 24])
sheet(wb.create_sheet('Officers'), ['Officer names', 'Rows with a note are the ones worth checking; the rest match your earlier patches.'],
  ['Japanese', 'Reading', 'English', 'Source', 'Note', 'Your change'], [[r[0], r[1], (r[3]+' '+r[4]).strip(), r[5], r[6] if len(r) > 6 else ''] for r in rd('tr/officer_names.tsv')[1:]], [14, 16, 24, 12, 60, 24])
sheet(wb.create_sheet('Places'), ['Cities, provinces, battlefields and tribes'],
  ['Kind', 'Japanese', 'English', 'Note', 'Your change'], [r + ['']*(4-len(r)) for r in rd('tr/place_names.tsv')], [14, 14, 26, 50, 24])
wb.save(f'{R}/glossary/RTK4_glossary.xlsx')
