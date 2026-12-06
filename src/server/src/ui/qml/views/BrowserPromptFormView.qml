pragma ComponentBehavior: Bound
import QtQuick
import Vicinae

Item {
    id: root
    required property BrowserPromptFormViewHost host

    FormView {
        id: formView
        anchors.fill: parent
        Component.onCompleted: {
            Qt.callLater(() => {
                formView.focusFirst();
                primaryInput.selectAll();
            });
        }

        FormField {
            id: primaryField
            label: root.host.primaryLabel
            info: root.host.primaryInfo
            error: root.host.primaryError

            FormTextInput {
                id: primaryInput
                text: root.host.primaryValue
                placeholder: root.host.primaryPlaceholder
                hasError: primaryField.error !== ""
                onTextEdited: root.host.primaryValue = text
            }
        }

        FormField {
            id: secondaryField
            visible: root.host.hasSecondary
            label: root.host.secondaryLabel
            error: root.host.secondaryError

            FormTextInput {
                text: root.host.secondaryValue
                placeholder: root.host.secondaryPlaceholder
                hasError: secondaryField.error !== ""
                onTextEdited: root.host.secondaryValue = text
            }
        }

        FormSeparator {
            visible: root.host.hasDropdown
        }

        FormField {
            visible: root.host.hasDropdown
            label: root.host.dropdownLabel

            SearchableDropdown {
                model: root.host.dropdownModel
                currentItem: root.host.selectedDropdown
                onActivated: item => root.host.selectDropdown(item)
            }
        }
    }
}
