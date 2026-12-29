# Stands before pause.py and shell.py: the page "Recomp" and its rows. ActionScript in Python's grammar, see tools/film_script.py.
# rcState: 0 the game's own rows have the focus, 1 our row in the Options has it, 2 our page is open. The film asks the port with FSCommand:Recomp ("open", "step:ROW:WAY"), and the port answers at once by calling rcCount and rcSet
if _root.rcState == None:
    _root.rcState = 0
    _root.rcN = 0
    _root.rcSel = 0
    _root.rcBusy = False
    _root.rcLabel = []
    _root.rcValue = []
    _root.rcHelp = []

def rcUp(k):
    return k == 38 or k == 87

def rcDown(k):
    return k == 40 or k == 83

def rcCount(n):
    _root.rcN = n

def rcSet(i, label, value, help):
    _root.rcLabel[i] = label
    _root.rcValue[i] = value
    _root.rcHelp[i] = help
    if _root.rcState == 2:
        _root.rcFill(i)

def rcKey():
    if _root.rcBusy == True:
        return
    _root.rcBusy = True
    _root.rcSoon = None
    if _root.rcHandle(Key.getCode()) != True:
        _root.optionsListener.rcOld()
    _root.rcBusy = False

# The game gives its listener a new function whenever the page comes: ours goes before it each time
def rcListen():
    l = _root.optionsListener
    if l.onKeyDown != None and l.onKeyDown.rcOurs != True:
        l.rcOld = l.onKeyDown
        l.onKeyDown = _root.rcKey

# A row that was just made, or sent to its first picture, still has that picture's `stop` before it: it gets the focus a picture later
def rcLater():
    if _root.rcSoon != None:
        _root.rcSoon.gotoAndPlay('_over')
        _root.rcSoon = None

def rcMove(to):
    _root.rcClip(_root.rcSel).gotoAndPlay('_out')
    _root.rcSel = (to + _root.rcN + 1) % (_root.rcN + 1)
    _root.rcClip(_root.rcSel).gotoAndPlay('_over')
    _root.rcExplain()

def rcOpen():
    geturl('FSCommand:Recomp', 'open')
    if not _root.rcN > 0:
        _root.soundError()
        return
    _root.soundSelect()
    _root.rcState = 2
    _root.rcFrame = _root._currentframe
    _root.rcHide()
    i = 0
    while i <= _root.rcN:
        _root.rcMake(i)
        _root.rcFill(i)
        i = i + 1
    _root.rcSel = 0
    _root.rcSoon = _root.rcClip(0)
    _root.rcExplain()

def rcShut():
    i = 0
    while i <= _root.rcN:
        _root.rcClip(i).removeMovieClip()
        i = i + 1
    _root.rcShow()
    _root.rcState = 0

def rcPage(k):
    if _root.rcUp(k):
        _root.rcScroll()
        _root.rcMove(_root.rcSel - 1)
    elif _root.rcDown(k):
        _root.rcScroll()
        _root.rcMove(_root.rcSel + 1)
    elif k == 16 or (k == 13 and _root.rcSel == _root.rcN):
        _root.soundCancel()
        _root.rcShut()
        _root.rcFocus()
    elif _root.rcSel < _root.rcN and (k == 13 or k == 39 or k == 68):
        _root.rcScroll()
        geturl('FSCommand:Recomp', 'step:' + _root.rcSel + ':1')
    elif _root.rcSel < _root.rcN and (k == 37 or k == 65):
        _root.rcScroll()
        geturl('FSCommand:Recomp', 'step:' + _root.rcSel + ':-1')

rcKey.rcOurs = True
_root.createEmptyMovieClip('rcTicker', 20001)
