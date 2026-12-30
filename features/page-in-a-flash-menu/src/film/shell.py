# The main menu. Its Options are five words below each other, 50 apart, the last one is Manage Saves; ours comes below it. The page itself is a list of smaller words in the same place, each with its value
def rcClip(i):
    return _root.master_mc.options_mc['rc' + i + '_btn']

def rcScroll():
    _root.soundClick()

def rcHelpLine(i, words):              # the line at the bottom looks its words up by number
    _root.ShellTextArray[i] = ['', words]
    _root.automaticScrolling(i, _root.rcLine)
    _root.rcLine = i

def rcExplain():
    _root.rcHelpLine(901 + _root.rcSel % 2 + 2 * _root.rcTurn, _root.rcHelp[_root.rcSel] if _root.rcSel < _root.rcN else 'Back to the options.')
    _root.rcTurn = 1 - _root.rcTurn

def rcMake(i):
    o = _root.master_mc.options_mc
    o.attachMovie('rcPlainRow', 'rc' + i + '_btn', 6000 + i)
    c = o['rc' + i + '_btn']
    c._xscale = 66
    c._yscale = 66
    c._x = 359.8
    c._y = 170 - 34 * (_root.rcN - i)
    m = c.text_mc.text_mask_mc         # room for a longer line than the game's words
    m._width = 900
    m._x = -450

def rcFill(i):
    t = _root.rcClip(i).text_mc
    t.text_txt.text = _root.rcLabel[i] + ': ' + _root.rcValue[i] if i < _root.rcN else 'BACK'
    _root.formatText(t, 'text_txt', 'text_mask_mc', 'center')

def rcAll(on):
    o = _root.master_mc.options_mc
    o.server_btn._visible = on
    o.game_btn._visible = on
    o.video_btn._visible = on
    o.audio_btn._visible = on
    o.loadgame_btn._visible = on
    o.recomp_btn._visible = on

def rcHide():
    _root.rcAll(False)

def rcShow():
    _root.rcAll(True)
    _root.master_mc.options_mc.recomp_btn.gotoAndStop('_off')

def rcFocus():
    _root.rcState = 1
    _root.rcSoon = _root.master_mc.options_mc.recomp_btn
    _root.rcHelpLine(900, 'Resolution, frame rate and the other settings of the PC version.')

def rcTick():
    _root.rcListen()
    _root.rcLater()
    o = _root.master_mc.options_mc
    if _root.rcState != 0 and _root._currentframe != _root.rcFrame:
        if _root.rcState == 2:
            _root.rcShut()
        _root.rcState = 0
        o.recomp_btn.gotoAndStop('_off')
    if o != None and o.recomp_btn == None:
        o.attachMovie('rcPlainRow', 'recomp_btn', 5999)
        c = o.recomp_btn
        c._x = 359.8
        c._y = 145.3
        c.text_mc.text_txt.text = 'RECOMP'
        _root.formatText(c.text_mc, 'text_txt', 'text_mask_mc', 'center')
    o.recomp_btn._alpha = o.audio_btn._alpha      # the page fades its words in and out

def rcHandle(k):
    o = _root.master_mc.options_mc
    if _root.ErrorPage == True or _root.TermsPage == True:
        return False
    if _root.rcState == 2:
        _root.rcPage(k)
        return True
    if o.recomp_btn == None:
        return False
    if _root.rcState == 0:
        if _root.options_btnSelect == 5 and _root.rcDown(k):
            _root.soundClick()
            o.loadgame_btn.gotoAndPlay('_out')
            _root.ScrollCheck('off')
            _root.rcLine = 80
            _root.rcFrame = _root._currentframe
            _root.rcFocus()
            return True
        return False
    if _root.rcUp(k):
        _root.soundClick()
        _root.rcState = 0
        o.recomp_btn.gotoAndPlay('_out')
        o.loadgame_btn.gotoAndPlay('_over')
        _root.ScrollCheck(o.loadgame_btn.text_mc)
        _root.automaticScrolling(80, _root.rcLine)
    elif k == 13:
        _root.rcOpen()
    elif k == 16:                      # the game goes back by itself, as from its row Manage Saves; that one never had the focus, and the line that leaves is ours
        _root.rcState = 0
        o.recomp_btn.gotoAndPlay('_out')
        _root.optionsListener.rcOld()
        o.loadgame_btn.gotoAndStop('_off')
        _root.helpbar_mc.helpbarInside_mc.helpbarinside_2_mc.helpbar_text_inside_mc.helpbar_txt.text = _root.ShellTextArray[_root.rcLine][1]
    return True

if _root.rcTurn == None:
    _root.rcTurn = 0
    _root.rcLine = 0
_root.rcTicker.onEnterFrame = _root.rcTick
