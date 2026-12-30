// SPDX-License-Identifier: GPL-3.0-or-later
// The buttons at the right of a page's rows, as one column: each is as wide
// as the longest text needs, and all end at one edge, where the switches,
// lists and sliders end too. PageScaffold has one; Button, Card and
// ExpanderRow find it by themselves, a page does nothing for it.
import QtQuick
import QtQuick.Templates as T

QtObject {
    id: column

    property var _joined: []
    property var _members: []
    property var _joinedRows: []
    property var _rows: []

    // by place in the row, counted from the right: a row may hold two buttons
    readonly property var widths: {
        const widest = []
        for (const button of _members)
            if (button && button.visible)
                widest[button.place] = Math.max(widest[button.place] ?? 0, Math.ceil(button.naturalWidth))
        return widest
    }
    // Some controls stand before a chevron and some do not: the others leave
    // that room too. A closed group counts, or opening it would move the page.
    readonly property real chevronRoom: _mixed ? Theme.actionIconSize + Theme.cardActionGap : 0
    readonly property bool _mixed: _before(true) && _before(false)

    function _before(chevron) {
        return _members.some(button => button?.visible && button.slot?.beforeChevron === chevron)
            || _rows.some(row => row && row.beforeChevron === chevron && row.shown && _holdsControl(row))
    }
    // a value to read is no control
    function _holdsControl(item) {
        return Array.from(item.children).some(child => child instanceof T.Control || _holdsControl(child))
    }

    // the right side of a card or of a row in a group
    function joinRow(row) {
        _joinedRows.push(row)
        Qt.callLater(_publish)
    }
    function leaveRow(row) {
        _joinedRows = _joinedRows.filter(other => other !== row)
        Qt.callLater(_publish)
    }

    function join(button) {
        _joined.push(button)
        Qt.callLater(_publish)
    }
    function leave(button) {
        _joined = _joined.filter(other => other !== button)
        Qt.callLater(_publish)
    }
    // many come at once with a list: one round for all of them
    function _publish() {
        _members = _joined.slice()
        _rows = _joinedRows.slice()
    }
}
