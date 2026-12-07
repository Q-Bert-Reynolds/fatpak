"""Reject module ABI and interrupt call chains reaching the borrowed page.

usage: python3 scripts/check_module_abi.py bin/GBCOS.sym <C sources>

C edges come from SDCC output and .banks metadata. Handwritten assembly gates
are explicitly audited below; a new unknown assembly gate fails the build.
Interrupts stay enabled while a module runs, so their handlers are roots too.
"""
import json
from pathlib import Path
import re
import sys
from bank_split import Module, FUNCTION_RE, BRANCH_RE
import utils

PAGE = utils.constants()['MODULE_PAGE']
PAGE2 = utils.constants()['MODULE_PAGE2']  # wide modules borrow it too (module_build.py writes which entries they use)
PAGE3 = utils.constants()['MODULE_PAGE3']
PAGE4 = utils.constants()['MODULE_PAGE4']
PAGE5 = utils.constants()['MODULE_PAGE5']  # the keyboard handlers ('ProcessKeyCodes' and its tables)

# Audited assembly: name -> what it can reach. Each must stay resident or save,
# switch and restore the page itself. EditorDraw switches only to bank 1 (RenderRow,
# the fonts' widths); rows are already lexed, so drawing never reaches KeywordLookup (page 13).
ASM = {
    '_ModuleAPIDriver': ['KBDriverInstall'],
    # The host-bound entry's imports are checked separately by sgb_data.py.
    # Standard bootstrap modules borrow page 13; loader helpers must not.
    '_ModuleAPIOverlay': ['_OverlayInstall', '_OverlayRestore'],
    '_OverlayInstall': ['_OverlayInstallBody'],
    '_OverlayRestore': ['_OverlayRestoreBody'],
    '_ModuleSum': [],
    'KBDriverInstall': ['KeyboardDriverInit', 'mem_Copy', '_SettingsSave', '_FileSaveSwap'],
    'KeyboardDriverInit': [], 'mem_Copy': [],
    '_tb_ClipLength': [], '_tb_Length': [], '_ByteSum': [],
    '_FileSaveSwap': ['_fs_SaveSwap'],
    '_EditorDraw': ['RenderRow'],
    '_WaitFrame': ['UpdateInput', '_FooterTick', 'ScrollBarFrame'],
    # ROM0 and resident bank 1 (src/ui/scrollbar.asm): the window's rows and LCD events, VRAM writes
    'ScrollBarFrame': ['_RenderStage', 'math_Divide32', 'math_Multiply', 'mem_CopyVRAM', 'RenderWaitDMA'],
    'RenderWindowRows': ['_RenderSetMapRow', 'mem_SetVRAM', 'RenderWaitDMA'],
    'ScrollForget': ['mem_Set'], 'math_Multiply': [], 'mem_SetVRAM': [], 'mem_CopyVRAM': [],
    '_ModuleAPIScrollBar': ['math_Divide32'], '_ModuleAPIScrollTo': ['math_Divide32'],
    '_FooterTick': ['_footer_Tick'],
    '_ClockRead': ['_rtc_Read'],
    '_ClockWrite': ['_rtc_Write'],
    'UpdateInput': ['ProcessKeyCodes'],
    'ProcessKeyCodes': [],  # page 15 with its jump tables and handlers
    '_RenderTextWidth': [], '_RTCRead': [], '_RTCWrite': [], '_KBListen': [], '_KBPopEvent': [], '_PadPressed': [],
    'RenderRow': [],
    '_RowAddress': ['RenderRowAddress'], '_AttrAddress': ['RenderRowAddress'],
    'RenderRowAddress': [], 'mem_Set': [],
    '_SGBProgress': [],
    '_BoxLine': ['BoxMap'], '_BoxCommit': ['BoxMap'],
    'BoxMap': ['BoxOffset', '_SetWindowBlock'], 'BoxOffset': [],
    '_DrawRow': ['DrawRow'],
    'DrawRow': ['RenderRowAddress', 'mem_Set', '_FooterCompose'],
    '_FooterCompose': ['FooterCompose'],
    'FooterCompose': ['_footer_Poll', '_RenderTextWidth'],
    '_BoxCells': ['RenderWaitDMA'], 'RenderWaitDMA': [],  # resident bank 1 (render.asm): VRAM writes
    '_RenderRawRow': [],  # resident bank 1: mem_Copy, mem_CopyVRAM (ROM0), the row upload
    '_ModuleAPIBackground': ['_BackgroundText', '_BackgroundBars', 'ScrollForget', 'RenderWindowRows'],  # resident ROM0 (render.asm); browser/viewer.c's C
    '_EditorRedraw': ['mem_Set'],  # ROM0 (render.asm); SGB_JUMP's client path is resident
    '_SetWindowBlock': [], '_SettingsSave': [],  # register writes; mem_Copy and its own loop (ROM0)
    '_ThemeApply': ['ThemeLoad', 'ThemeWindow', 'ThemeRestore', 'TextPalette', 'sgb_SetPal', '_EditorInvertCursor'],  # ROM0 (theme.asm); SGB_JUMP's client path is resident
    'ThemeLoad': ['ThemeWindow', 'ThemeRestore', 'mem_Copy', 'ColorSum', 'InkAddress', 'TextPalette'],
    'ThemeWindow': [], 'ThemeRestore': [], 'TextPalette': [], 'ColorSum': [], 'InkAddress': [], 'mem_Copy': [],
    '_ThemeWidth': ['StyledWidth'], 'StyledWidth': [],  # ROM0: the theme's looks and the fonts' widths
    'sgb_SetPal': ['sgb_PacketTransfer'], 'sgb_PacketTransfer': [], '_EditorInvertCursor': [],
    # ScrollRows -> Layout: ROM0 renderer and row-table helpers only
    '_RenderSetMapRow': [], '_RenderStage': ['RenderWindowRows'], '_tb_ScrollRows': [],
    '_tb_Read': [],  # ROM0 text buffer readers
    '_FileLoadFile': ['_fs_LoadFile'],  # BANKED_C stub (ROM0)
    '_FileViewRead': ['_fs_ViewRead'],  # BANKED_C stub (ROM0)
    '_ClockFatTime': ['_rtc_FatTime'],  # BANKED_C stub (ROM0)
    '___memcpy': [],  # FatFs disk/memory helpers (ROM0)
    '_memset': [],  # FatFs disk/memory helpers (ROM0)
    '_strchr': [],  # FatFs disk/memory helpers (ROM0)
    '_memcmp': [],  # FatFs disk/memory helpers (ROM0)
    '_sd_ReadSector': [],  # FatFs disk/memory helpers (ROM0)
    '_sd_WriteSector': [],  # FatFs disk/memory helpers (ROM0)
    '_sd_Init': [],  # FatFs disk/memory helpers (ROM0)
    '_ModuleAPIFar': ['FarCallInline'], 'FarCallInline': [],  # ROM0
    '_ModuleAPIAbort': [],  # runtime.asm: ModAbort is ModuleAbort's second label (FIXED)
    '_RestartDevice': [],  # ROM0: resets the cart and waits
    '_ModuleSwapRAM': [],  # bank 1: its copy, compare and mem_Set (ROM0), RenderWaitDMA
    '_ModuleAbort': [],  # bank 1: restores ModuleEnter's stack and far-call depth, returns from it
    '___sdcc_call_hl': ['_src_editor_build_c_BuildProgress'],  # ROM0; ModProgress(0)'s only function pointer
    '_PutNumber': ['math_Divide32'], 'math_Divide32': [],  # ROM0 (strings.asm, math.asm)
    '_PutStr': ['StrAt'], 'StrAt': [], '_Str': ['_PutStr'],  # ROM0 (strings.asm): the language in PSRAM
    # FIND.MOD's ModInput -> PadKey -> OSKToggle/OSKPress: the on-screen keyboard, ROM0 leaves (osk.asm)
    '_OSKDraw': [], '_OSKShow': [], '_OSKSelect': [], '_OSKGetKey': [],
    # FIND.MOD's ModGoto (Refresh) and ModType (HandleKey): the text buffer, undo and window code they reach, ROM0,
    # resident bank 1 and pages 14-15 (scripts/check_module_abi.py checks none is on a borrowed page)
    '_tb_RowStart': ['TBRowStartC'], 'TBRowStartC': ['TBLineStart', 'TBLineState', 'TBScanRow', 'TBStartScan'],
    'TBLineStart': ['TBReadSeek'], 'TBReadSeek': ['TBLogToPhys', 'TBPhysAddr'], 'TBLogToPhys': ['TBGapLength'],
    'TBGapLength': [], 'TBPhysAddr': [], 'TBLineState': ['TBCheckState', 'TBResetState'],
    'TBCheckState': ['TBCheckRun', 'TBCheckpoint', 'TBLogToPhys', 'TBMin', 'TBPhysRun'],
    'TBCheckRun': ['TBCheckRunMD'], 'TBCheckRunMD': [], 'TBCheckpoint': [], 'TBMin': [], 'TBPhysRun': [],
    'TBResetState': [],
    'TBScanRow': ['TBCheckEnd', 'TBCheckFind', 'TBCommit', 'TBDrawChar', 'TBLex', 'TBReadNext', 'TBReadSeek'],
    'TBCheckEnd': [], 'TBCheckFind': [], 'TBCommit': [], 'TBDrawChar': [],
    'TBLex': ['StyledWidth', 'TBLexCode', 'TBLexMD'],
    'TBLexCode': ['TBIsCodeWord', 'TBPeekNext', 'TBPeekWord', 'TBSetMode'], 'TBIsCodeWord': ['TBIsWord'],
    'TBIsWord': [], 'TBPeekNext': ['TBCheckEnd', 'TBReadNext', 'TBReadSeek'], 'TBReadNext': ['TBReadSeek'],
    'TBPeekWord': ['KeywordLookup', 'TBCheckEnd', 'TBIsCodeWord', 'TBReadNext', 'TBReadSeek'], 'KeywordLookup': [],
    'TBSetMode': [], 'TBLexMD': ['TBIsWord', 'TBPeekFence', 'TBPeekHeading'],
    'TBPeekFence': ['TBCheckEnd', 'TBReadNext', 'TBReadSeek'],
    'TBPeekHeading': ['TBCheckEnd', 'TBReadNext', 'TBReadSeek'], 'TBStartScan': ['TBLength'],
    'TBLength': ['TBGapLength'], '_tb_Render': ['TBRender'], 'TBRender': [], '_tb_NextRow': ['TBNextRow'],
    'TBNextRow': ['TBScanRow', 'TBStartScan', 'TBSyncState'],
    'TBSyncState': ['TBLineStart', 'TBLineState', 'TBResetState', 'TBScanRow'], '_tb_LineStart': ['TBLineStartC'],
    'TBLineStartC': ['TBLineStart'], '_RenderCursorX': [], '_tb_GetChar': ['TBReadSeek'], '_HeadingCharWidth': [],
    '_tb_CountLines': ['TBCountLines'], 'TBCountLines': ['TBLogToPhys', 'TBMin', 'TBPhysRun'],
    '_TerminalCursor': ['RenderWaitDMA', 'mem_SetVRAM'], # ROM0: terminal borrows/restores the resident cursor tile
    '_FieldCaret': ['gbdk_MoveSprite'], '_ModuleAPIField': ['_RowAddress', '_RenderTextWidth', '_FieldCaret', 'gbdk_MoveSprite'],
    '_EditorShowCursor': ['RenderCursorX', 'gbdk_MoveSprite'], 'RenderCursorX': ['RenderRowAddress'],
    'gbdk_MoveSprite': [], '_Redo': ['_undo_Redo'], '_log_Read': [],
    '_tb_DeleteRange': ['TBEdited', 'TBMin', 'TBMoveGap', 'TBPhysRun', 'mem_Set'], 'TBEdited': [],
    'TBMoveGap': ['TBChunkLimit', 'TBCopyChunk', 'TBGapLength', 'TBMin', 'TBPhysRun', 'TBRunBack'],
    'TBChunkLimit': ['TBGapLength', 'TBMin'], 'TBCopyChunk': ['TBPhysRun', 'mem_Copy', 'mem_Set'], 'TBRunBack': [],
    '_log_RestoreText': ['TBMoveGap'], '_Undo': ['_undo_Undo'],
    '_tb_Insert': ['TBEdited', 'TBGapLength', 'TBMoveGap', 'TBPhysAddr'],
    '_tb_Copy': ['TBClipAddr', 'TBClipAdvance', 'TBClipChunk', '_tb_Read', 'mem_Copy'],
    'TBClipAddr': ['TBPhysRunFrom'], 'TBPhysRunFrom': [], 'TBClipAdvance': [], 'TBClipChunk': ['TBMin'],
    '_KBPeekKey': [], '_UndoDeleting': ['_undo_Deleting'], '_log_SaveText': [], '_log_Write': [],
    '_tb_Paste': ['TBClipAddr', 'TBClipAdvance', 'TBClipChunk', 'TBEdited', 'TBGapLength', 'TBMoveGap', '_tb_Append', '_tb_ClipLength', 'mem_Copy'],
    '_tb_Append': ['TBEdited', 'TBGapLength', 'TBMin', 'TBPhysRun'], '_UndoInserted': ['_undo_Inserted'],
    '_tb_RenderRows': ['TBRenderRows'],
    'TBRenderRows': ['RenderRowAddress', 'RowBegin', 'RowsBlank', 'TBLength', 'TBRowStateAddress', 'TBScanRow', 'TBStoreRowStart', 'TBSyncState'],
    'RowBegin': ['RenderRowAddress'], 'RowsBlank': ['RenderRowAddress', 'mem_Set'], 'TBRowStateAddress': [],
    'TBStoreRowStart': ['TBRowStateAddress'], '_FileCommitWindow': ['_fs_CommitWindow'],
    '_FileLoadWindow': ['_fs_LoadWindow'], '_tb_Empty': [], '_UndoClear': ['_undo_Clear'],
    '_DocLineStart': ['_fs_DocLineStart'], '_tb_Delete': ['TBEdited', 'TBLength', 'TBMoveGap', 'TBPhysAddr'],
    # Column selection (src/editor/column.asm), from ModGoto's Refresh and ModType's HandleKey: resident bank 1 but
    # for ColumnHighlight (page 6) and ColumnMove (page 11)
    '_InColumn': [], '_ColumnHighlight': ['ColumnHighlight'], '_ColumnMove': ['ColumnMove'],
    'ColumnHighlight': ['ColBlock', '_tb_LineStart', '_tb_GetChar', 'ColClip', 'ColIndex', 'ColPut'],
    'ColumnMove': ['_InColumn', 'ColCorners', '_tb_LineStart', 'ColLineEnd', '_tb_Length', 'ColAt', 'ColPut'],
    '_ColumnCopy': ['ColBlock', '_tb_ClipStart', 'ColRange', '_tb_ClipAppend', 'ColNextLine', 'ColTooBig'],
    '_ColumnEdit': ['ColumnEdit'], 'ColumnEdit': ['ColCheckKey', 'ColBlock', 'ColRange', 'ColAtEnd', 'ColPut', 'ColReplace', 'ColNextLine', 'ColAt'],
    'ColBlock': ['ColCorners', '_tb_LineStart', 'ColPut', '_tb_CountLines'], 'ColCorners': ['ColColumn'],
    'ColColumn': ['_tb_LineStart'], 'ColAt': ['ColAtEnd'], 'ColAtEnd': ['_tb_Length', '_tb_GetChar'],
    'ColLineEnd': ['ColAtEnd'], 'ColRange': ['ColAt', 'ColPut', 'ColPart'], 'ColNextLine': ['ColLineEnd', 'ColPut'],
    'ColInsert': ['_tb_Insert'], 'ColPut': [], 'ColPart': [], 'ColClip': [], 'ColIndex': [], 'ColJoin': [],
    'ColClipLeft': [], '_tb_ClipStart': [], '_tb_ClipGet': ['TBClipAddr'],
    '_tb_ClipAppend': ['ClipGrow', 'TBClipAddr', 'TBClipAdvance', 'TBClipChunk', '_tb_Read', 'mem_Copy'],  # (_tb_Copy's loop)
    'ClipGrow': [], '_tb_ClipChar': ['ClipGrow', 'TBClipAddr'],
    # Multiple selections (src/editor/carets.asm): page 4 behind resident thunks
    '_InCarets': [], '_CaretHighlight': ['CaretHighlight'], '_CaretEdit': ['CaretEdit'], '_CaretCopy': ['CaretCopy'], '_CaretBlink': ['CaretBlink'], 'CaretBlink': [],
    '_CaretPush': ['CaretPush'], '_CaretFound': ['CaretFound'],
    'CaretHighlight': ['_InCarets', 'CaretAt', 'CaretSprite', 'CaretSpan', 'CaretNext'],
    'CaretSprite': ['ColIndex', 'RenderCursorX', 'gbdk_SetSpriteTile', 'gbdk_MoveSprite'], 'gbdk_SetSpriteTile': [],
    'CaretSpan': ['ColPut', 'ColIndex', 'CaretClip'], 'CaretClip': [], 'CaretNext': [], 'CaretAt': ['ColIndex'],
    'CaretEdit': ['ColCheckKey', 'CaretAll', 'CaretLoad', '_tb_Length', 'ColPut', 'ColReplace', 'CaretAt', 'CaretNext', 'CaretRemove'],
    'CaretCopy': ['CaretAll', '_tb_ClipStart', 'CaretLoad', '_tb_ClipAppend', 'CaretNext', '_tb_ClipChar', 'ColTooBig', 'CaretRemove'],
    'CaretPush': ['_InColumn', 'CaretSelection', 'CaretInsert'], 'CaretFound': ['CaretSelection', 'CaretAt', 'CaretRemove'],
    'CaretAll': ['CaretSelection', 'CaretInsert'], 'CaretSelection': [], 'CaretInsert': ['CaretAt', 'ColIndex', 'ColPut'],
    'CaretRemove': ['CaretAt'], 'CaretLoad': ['CaretAt', 'ColPut', 'ColPart'],
    'ColCheckKey': ['_tb_ClipLength'], 'ColTooBig': ['_Str', '_ShowMessage'],
    'ColReplace': ['ColPart', 'ColJoin', '_UndoDeleting', '_tb_DeleteRange', 'ColPut', 'ColClipLeft', '_tb_ClipGet', 'ColInsert', '_UndoInserted'],
    # BROWSER.MOD's ModList and ModEntry: FileList's banked stubs (fatfs.asm)
    '_ModuleAPIDirectory': ['_fs_Directory'], '_ModuleAPIList': ['_fs_List'], '_ModuleAPIEntry': ['_fs_ListEntry'], '_ModuleAPISession': ['_fs_SessionSave'], '_ModuleAPIWait': ['_MenuKey'],
    # interrupt handlers
    'VBLInterrupt': ['gbdk_DMATransfer', 'LatchPad'],
    'LCDInterrupt': ['RenderLCDInterrupt'],  # via rLCDInterrupt; the editor's handler
    'SerialInterrupt': ['PS2KeyboardInterrupt'],
    'gbdk_DMATransfer': [], 'LatchPad': [], 'RenderLCDInterrupt': [], 'PS2KeyboardInterrupt': [],
}
INTERRUPTS = ['VBLInterrupt', 'LCDInterrupt', 'SerialInterrupt']
# Not followed for wide modules: FatFs calls get_fattime (RTC, page 12) only when it creates or
# writes a file, and the only file entry wide modules use (ModFile and ModLoad -> fs_LoadFile) opens read-only.
WIDE_UNREACHED = {'_get_fattime'}


def check(sources, symbol_path):
    modules = [Module(Path(source), Path('build')) for source in sources]
    destinations = {name: dest for module in modules for name, dest in module.functions.items()}
    edges = {}
    for module in modules:
        current = None
        for line in module.lines:
            if match := FUNCTION_RE.match(line):
                current = module.name('_' + match[1])
                edges[current] = []
            elif current and (match := BRANCH_RE.match(line)):
                edges[current].append(module.name(match[2]))
    symbols = {}
    for line in Path(symbol_path).read_text().splitlines():
        if match := re.match(r'([\da-f]+):([\da-f]+) (\w+)$', line):
            symbols[match[3]] = (int(match[1], 16), int(match[2], 16))
    abi = json.loads(Path('modules/abi.json').read_text())
    def walk(roots, pages, unreached=()):
        visited = set(unreached)

        def visit(name, chain):
            if name in visited:
                return
            visited.add(name)
            chain = chain + [name]
            if destinations.get(name) in pages:
                raise ValueError(f'module ABI reaches a borrowed page ({destinations[name]}): ' + ' -> '.join(chain))
            if name in edges:
                for target in edges[name]:
                    visit(target, chain)
            elif name in ASM:
                if name not in symbols:
                    raise ValueError('audited assembly gate is missing from the symbols: ' + name)
                bank, address = symbols[name]
                if 0xA000 <= address < 0xBD00 and str(bank) in pages:
                    raise ValueError('assembly ABI gate moved into a borrowed page: ' + name)
                for target in ASM[name]:
                    visit(target, chain)
            else:
                raise ValueError('unaudited assembly ABI gate: ' + ' -> '.join(chain))
        for name in roots:
            visit(name, [])
        return visited
    for module in modules:
        if module.source == Path('src/modules/runtime.c'):
            for name, dest in module.functions.items():
                if dest not in ('FIXED', 'ROM0'):
                    raise ValueError('module runtime must remain resident: ' + name)
    visited = walk(['_ModuleAPI' + name for name, *_ in abi['entries']] + INTERRUPTS, {str(PAGE)})
    wide = Path('build/modules/wide.txt')
    wide = wide.read_text().split() if wide.exists() else []
    walk(wide + INTERRUPTS, {str(PAGE), str(PAGE2), str(PAGE3), str(PAGE4), str(PAGE5)}, WIDE_UNREACHED)
    print(f'module ABI: {len(visited)} reachable functions, no page-{PAGE} imports; {len(wide)} wide entries clear of pages {PAGE2}, {PAGE3}, {PAGE4} and {PAGE5}')


if __name__ == '__main__':
    check(sys.argv[2:], sys.argv[1])
