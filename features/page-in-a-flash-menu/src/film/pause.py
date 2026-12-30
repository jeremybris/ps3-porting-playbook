# The pause menu. Its list stands on the last row, Quit, and grows upwards; every row is 30 high. Ours comes between Audio and Quit: the list goes up by one row and Quit stays where it is
def rcClip(i):
    return _root.buttonHolder_mc['rc' + i + '_mc']

def rcScroll():
    _root.soundScroll()

def rcExplain():
    pass

def rcMake(i):
    h = _root.buttonHolder_mc
    if i < _root.rcN:
        h.attachMovie('rcValueRow', 'rc' + i + '_mc', 6000 + i)
    else:
        h.attachMovie('rcPlainRow', 'rc' + i + '_mc', 6000 + i)
    c = h['rc' + i + '_mc']
    c._x = 30
    c._y = -29.9 - 30 * (_root.rcN - i)

def rcFill(i):
    t = _root.rcClip(i).text_mc
    t.text_txt.text = _root.rcLabel[i] if i < _root.rcN else 'BACK'
    if i < _root.rcN:
        t.current_txt.text = _root.rcValue[i]
    _root.formatText(t, 'text_txt', 'text_mask_mc', 'left')

def rcEach(way):
    h = _root.buttonHolder_mc
    names = ['button1_mc', 'button2_mc', 'button3_mc', 'button4_mc', 'button5_mc', 'button6_mc', 'options1_mc', 'options2_mc', 'options3_mc', 'options4_mc']
    i = 0
    while i < 10:
        c = h[names[i]]
        if way == 0:
            _root.rcSeen[i] = c._visible
            c._visible = False
        else:
            c._visible = _root.rcSeen[i]
        i = i + 1

def rcHide():
    h = _root.buttonHolder_mc
    _root.rcSeen = []
    _root.rcEach(0)
    c = h.recomp_mc                    # our row becomes the page's heading
    c._x = 0
    c._y = -29.9 - 30 * (_root.rcN + 1)
    c.gotoAndStop('_off')

def rcShow():
    c = _root.buttonHolder_mc.recomp_mc
    _root.rcEach(1)
    c._x = 30
    c._y = -29.9
    c.gotoAndStop('_off')

def rcFocus():
    _root.rcState = 1
    _root.rcSoon = _root.buttonHolder_mc.recomp_mc

def rcNear(c, y):
    return c._y > y - 1 and c._y < y + 1

def rcTick():
    _root.rcListen()
    _root.rcLater()
    h = _root.buttonHolder_mc
    if h == None:
        return
    if _root.rcState == 2:
        if _root._currentframe != _root.rcFrame:
            _root.rcShut()
        return
    there = h.options4_mc != None and _root.rcNear(h.options1_mc, -149.9) and _root.rcNear(h.options2_mc, -119.9) and _root.rcNear(h.options3_mc, -89.9) and _root.rcNear(h.options4_mc, -59.9)
    if there and h.recomp_mc == None:
        h.attachMovie('rcPlainRow', 'recomp_mc', 5999)
        c = h.recomp_mc
        c._x = 30
        c._y = -29.9
        c.text_mc.text_txt.text = 'RECOMP'
        _root.formatText(c.text_mc, 'text_txt', 'text_mask_mc', 'left')
    off = _root.rcOff
    if off == 0:
        _root.rcBase = h._y
    if there and off < 30:
        off = off + 10
    if not there and off > 0:
        off = off - 10
    if off != _root.rcOff:
        _root.rcOff = off
        h._y = _root.rcBase - off
        h.button6_mc._y = -29.9 + off
        h.recomp_mc._visible = off == 30
    if _root.rcState == 1 and not there:
        _root.rcState = 0
        h.recomp_mc.gotoAndStop('_off')

def rcHandle(k):
    h = _root.buttonHolder_mc
    if _root.popup != False or _root.popup2 != False:
        return False
    if _root.rcState == 2:
        _root.rcPage(k)
        return True
    if h.recomp_mc == None or _root.rcOff == 0:
        return False
    s = _root.options_btnSelect
    if _root.rcState == 0:
        if (s == 9 and _root.rcDown(k)) or (s == 10 and _root.rcUp(k)):
            _root.soundScroll()
            if s == 9:
                h.options4_mc.gotoAndPlay('_out')
            else:
                h.button6_mc.gotoAndPlay('_out')
            h.recomp_mc.gotoAndPlay('_over')
            _root.ScrollCheck('recomp_mc')
            _root.rcState = 1
            return True
        return False
    if _root.rcUp(k) or _root.rcDown(k):
        _root.soundScroll()
        _root.rcState = 0
        h.recomp_mc.gotoAndPlay('_out')
        _root.options_btnSelect = 9 if _root.rcUp(k) else 10
        n = 'options4_mc' if _root.rcUp(k) else 'button6_mc'
        h[n].gotoAndPlay('_over')
        _root.ScrollCheck(n)
    elif k == 13:
        _root.rcOpen()
    elif k == 16:                      # the game goes back by itself, as from its row Audio
        _root.rcState = 0
        h.recomp_mc.gotoAndPlay('_out')
        _root.options_btnSelect = 9
        return False
    return True

if _root.rcOff == None:
    _root.rcOff = 0
_root.rcTicker.onEnterFrame = _root.rcTick
