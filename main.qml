import QtQuick 2.12
import QtQuick.Controls 2.5

ApplicationWindow {
    visible: true
    width: 640
    height: 480
    title: qsTr("Scroll")

    Button {
            text: "点击导出docx"
            anchors.centerIn: parent
            onClicked: {
                //直接调用C++写死参数的函数，qml不用传任何参数
                let ret = DocxHelperObj.exportDocx()
                console.log("导出结果", ret)
            }
        }
}
