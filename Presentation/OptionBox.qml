import QtQuick

// A drop-down list that always shows the current value, also after its options
// changed.
SelectBox {
    id: root

    /// Objects with a text and a value.
    required property var options
    required property var current
    signal selected(var value)

    function showCurrent(): void {
        currentIndex = options.findIndex(option => option.value === current);
    }

    textRole: "text"
    valueRole: "value"
    model: options
    onModelChanged: showCurrent()
    onCurrentChanged: showCurrent()
    Component.onCompleted: showCurrent()
    onActivated: selected(currentValue)
}
