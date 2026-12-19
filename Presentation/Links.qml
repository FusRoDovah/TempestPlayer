pragma Singleton
import QtQuick

// Lets any text ask for a page, without every page passing it on.
QtObject {
    signal artistRequested(string name)
}
