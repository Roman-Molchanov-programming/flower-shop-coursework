pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    width: 1480
    height: 860
    visible: true
    title: "Информационная система цветочного магазина"
    color: "#F6F5ED"

    // Vintage Garden botanical green palette
    readonly property color bgMain: "#F6F5ED"
    readonly property color cardBg: "#FDFCF8"
    readonly property color cardLychee: "#F1F0E2"
    readonly property color cardMelon: "#D5D9A0"
    readonly property color cardPowder: "#E5E8C8"
    readonly property color borderRose: "#8E9650"
    readonly property color borderSoft: "#D1D5AE"
    readonly property color textPlum: "#3E2614"
    readonly property color textMuted: "#6E563E"
    readonly property color inputBg: "#FAF9F1"
    readonly property color inputBorder: "#BFC494"
    readonly property color accentPink: "#6B783B"
    readonly property color accentHover: "#54602D"
    readonly property color accentSoftBg: "#EEF0DC"
    readonly property color floralRose: "#A7626B"
    readonly property color warnBg: "#F9ECEC"
    readonly property color warnBorder: "#C18D91"
    readonly property color warnText: "#7C2D38"
    readonly property color okBg: "#EDF2DE"
    readonly property color okBorder: "#909752"
    readonly property color okText: "#36461A"
    readonly property color infoBg: "#F6F0E4"
    readonly property color infoBorder: "#CBB89D"
    readonly property color infoText: "#6E4F28"

    property int currentTab: 0
    property string searchQuery: ""
    property int selectedCategoryFilter: -1
    property int supplierCategoryFilter: -1
    property int orderStatusFilter: 0
    property string toastMessage: ""
    property bool toastIsError: false
    property int bouquetDraftRevision: 0
    property int cartRevision: 0

    // Bouquet suggestion / modal preset state
    property string selectedFavoriteSku: ""
    property string recommendationStatusMessage: ""
    property bool recommendationInsufficientStock: false
    property var bouquetRecommendations: []
    property string pendingBouquetTitle: ""
    property string pendingBouquetStyle: ""

    // Lightbox popup state for photo preview
    property string lightboxImageUrl: ""
    property string lightboxTitle: ""
    property string lightboxEntityKind: ""
    property string lightboxEntityKey: ""
    property var lightboxSlotRef: null

    // Employee management state
    property var employeesList: []

    // Admin modal viewer state
    property string adminModalTitle: ""
    property string adminModalText: ""

    function refreshEmployeesList() {
        if (ShopBridge !== null && ShopBridge.isAdmin) {
            employeesList = ShopBridge.getEmployeesList()
        } else {
            employeesList = []
        }
    }

    Connections {
        target: ShopBridge
        function onAuthChanged() {
            root.refreshEmployeesList()
            if (ShopBridge !== null && !ShopBridge.isAuthenticated) {
                if (root.currentTab === 1 || root.currentTab === 4) {
                    root.currentTab = 0
                }
                loginDialog.open()
            } else if (ShopBridge !== null && ShopBridge.isAuthenticated) {
                if (!ShopBridge.isAdmin && (root.currentTab === 1 || root.currentTab === 4)) {
                    root.currentTab = 0
                }
                loginDialog.close()
            }
        }
        function onDataChanged() {
            root.refreshEmployeesList()
        }
    }

    function categoryLabel(catIndex) {
        switch (catIndex) {
            case 0: return "Срезанные цветы"
            case 1: return "Горшечные и экзотика"
            case 2: return "Сухоцветы"
            case 3: return "Горшки и вазы"
            case 4: return "Уход и грунт"
            case 5: return "Упаковка и ленты"
            default: return "Все категории"
        }
    }

    function categoryItemsPool(catIndex) {
        switch (catIndex) {
            case 0: return ["Роза Эквадор Explorer", "Роза Кения Avalanche", "Эвкалипт Популус", "Пионовидная роза Juliet", "Гипсофила белая"]
            case 1: return ["Фикус Бонсай", "Монстера Деликатесная", "Спатифиллум"]
            case 2: return ["Лагурус натуральный", "Хлопок натуральный"]
            case 3: return ["Ваза стеклянная цилиндр", "Кашпо керамическое белое"]
            case 4: return ["Подкормка Chrysal", "Грунт универсальный цветочный"]
            case 5: return ["Лента атласная", "Крафт-бумага флористическая", "Пленка матовая корейская"]
            default: return []
        }
    }

    function showToast(msg, isErr) {
        toastMessage = msg
        toastIsError = isErr
        toastTimer.restart()
    }

    function calcCartTotal() {
        if (ShopBridge === null) return 0.0
        let items = ShopBridge.cartItems || []
        let sum = 0.0
        for (let i = 0; i < items.length; ++i) {
            sum += Number(items[i].lineTotal || 0)
        }
        return sum
    }

    function calcBouquetComponentsTotal() {
        let _rev = root.bouquetDraftRevision
        if (ShopBridge === null) return 0.0
        let draft = ShopBridge.bouquetDraft || []
        let sum = 0.0
        for (let i = 0; i < draft.length; ++i) {
            sum += Number(draft[i].unitPrice || 0) * Number(draft[i].quantity || 0)
        }
        return sum
    }

    function calcAccessories() {
        if (ShopBridge === null) return []
        let items = ShopBridge.catalogItems || []
        let res = []
        for (let i = 0; i < items.length; ++i) {
            let it = items[i]
            let cat = Number(it.category)
            if (cat === 3 || cat === 4 || cat === 5 || String(it.typeTag || "") === "ACCESSORY") {
                if (Number(it.stock || 0) > 0) {
                    res.push(it)
                }
            }
        }
        return res
    }

    function isAccessoryOrCareItem(item) {
        if (!item) return false
        if (item.isAccessory === true) return true
        let cat = Number(item.category)
        return cat === 3 || cat === 4 || cat === 5
    }

    function isIncompatibleWithCutFlowers(item) {
        if (!item) return false
        if (item.isPotted === true || item.isDried === true) return true
        let cat = Number(item.category)
        return cat === 1 || cat === 2
    }

    function addQuickAccessoryByKeyword(keyword) {
        if (ShopBridge === null) return
        let items = ShopBridge.availableAccessories || []
        let q = String(keyword || "").toLowerCase()
        for (let i = 0; i < items.length; ++i) {
            let title = String(items[i].title || "").toLowerCase()
            if (title.indexOf(q) !== -1 && Number(items[i].stock || 0) > 0) {
                ShopBridge.addBouquetComponent(items[i].sku, 1)
                root.bouquetDraftRevision += 1
                return
            }
        }
        let fallbackCat = (q.indexOf("chrysal") !== -1 || q.indexOf("подкорм") !== -1) ? 4 : 5
        for (let i = 0; i < items.length; ++i) {
            if (Number(items[i].category) === fallbackCat && Number(items[i].stock || 0) > 0) {
                ShopBridge.addBouquetComponent(items[i].sku, 1)
                root.bouquetDraftRevision += 1
                return
            }
        }
        root.showToast("Подходящий аксессуар не найден в наличии на складе", true)
    }

    function computeBouquetQuality(bQty) {
        if (ShopBridge === null) {
            return {
                isEmpty: true, hasWarnings: false, warningCount: 0, totalStems: 0,
                isEvenCount: false, evenStems: false, hasCareConflict: false, hasConflict: false,
                missingCare: false, missingWrap: false, hasStockShortage: false,
                maxPossibleBouquets: 0, bottleneckTitle: "", bottleneckSupplierHint: "", lines: []
            }
        }
        return ShopBridge.evaluateBouquetQuality(bQty)
    }

    function syncDefaultFavoriteSku() {
        if (ShopBridge === null) return
        if (selectedFavoriteSku === "") return
        let flowers = ShopBridge.availableFlowers
        if (!flowers || flowers.length === 0) {
            selectedFavoriteSku = ""
            if (favoriteFlowerCombo) favoriteFlowerCombo.editText = ""
            return
        }
        let exists = false
        for (let i = 0; i < flowers.length; ++i) {
            if (flowers[i].sku === selectedFavoriteSku) {
                exists = true
                if (favoriteFlowerCombo && !favoriteFlowerCombo.activeFocus) {
                    favoriteFlowerCombo.editText = flowers[i].title
                }
                break
            }
        }
        if (!exists) {
            selectedFavoriteSku = ""
            if (favoriteFlowerCombo && !favoriteFlowerCombo.activeFocus) {
                favoriteFlowerCombo.editText = ""
            }
        }
    }

    function refreshRecommendations() {
        if (ShopBridge === null) return
        if (selectedFavoriteSku === "") {
            bouquetRecommendations = []
            recommendationInsufficientStock = false
            recommendationStatusMessage = ""
            return
        }
        let rawBudget = prefBudgetInput ? parseFloat(prefBudgetInput.text.trim().replace(",", ".")) : 80.0
        if (isNaN(rawBudget) || rawBudget <= 0) rawBudget = 80.0
        let bCount = assembleCountSpin ? assembleCountSpin.value : 1
        let res = ShopBridge.recommendBouquets(selectedFavoriteSku, rawBudget, bCount)
        bouquetRecommendations = res.options || []
        recommendationStatusMessage = res.statusMessage || ""
        recommendationInsufficientStock = Boolean(res.insufficientStock)
    }

    function openAdminDocumentModal(docKind) {
        if (ShopBridge === null) return
        adminMenuPopup.close()
        if (docKind === "report") {
            adminModalTitle = "Сводный отчёт (data/shop_report.txt)"
            adminModalText = ShopBridge.readRootReport()
        } else {
            adminModalTitle = "Журнал событий (data/shop_log.txt)"
            adminModalText = ShopBridge.readRootLog()
        }
        adminDocumentDialog.open()
    }

    Timer {
        id: toastTimer
        interval: 3500
        onTriggered: root.toastMessage = ""
    }

    Connections {
        target: ShopBridge
        function onNotification(message, isError) {
            root.showToast(message, isError)
        }
        function onDataChanged() {
            root.bouquetDraftRevision += 1
            root.syncDefaultFavoriteSku()
            root.refreshRecommendations()
        }
        function onDraftChanged() {
            root.bouquetDraftRevision += 1
        }
    }

    Component.onCompleted: {
        if (ShopBridge !== null) {
            root.bouquetDraftRevision += 1
            root.syncDefaultFavoriteSku()
            root.refreshRecommendations()
            root.refreshEmployeesList()
            if (!ShopBridge.isAuthenticated) {
                loginDialog.open()
            }
        }
    }

    // Crisp vector pencil icon (signals editable numeric input)
    component PencilIcon: Canvas {
        id: pencilCanvas
        property color iconColor: root.textMuted
        implicitWidth: 11
        implicitHeight: 11
        onIconColorChanged: requestPaint()
        onPaint: {
            let ctx = getContext("2d")
            ctx.reset()
            ctx.strokeStyle = pencilCanvas.iconColor
            ctx.fillStyle = pencilCanvas.iconColor
            ctx.lineWidth = 1.25
            ctx.lineCap = "round"
            ctx.lineJoin = "round"
            ctx.beginPath()
            ctx.moveTo(2.0, 9.2)
            ctx.lineTo(2.8, 6.7)
            ctx.lineTo(7.8, 1.7)
            ctx.lineTo(9.4, 3.3)
            ctx.lineTo(4.4, 8.3)
            ctx.closePath()
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(6.7, 2.8)
            ctx.lineTo(8.3, 4.4)
            ctx.stroke()
        }
    }

    // Crisp vector trash icon (quick remove from cart)
    component TrashIcon: Canvas {
        id: trashCanvas
        property color iconColor: root.warnText
        implicitWidth: 14
        implicitHeight: 14
        onIconColorChanged: requestPaint()
        onPaint: {
            let ctx = getContext("2d")
            ctx.reset()
            ctx.strokeStyle = trashCanvas.iconColor
            ctx.lineWidth = 1.35
            ctx.lineCap = "round"
            ctx.lineJoin = "round"
            // Lid
            ctx.beginPath()
            ctx.moveTo(2.2, 3.6)
            ctx.lineTo(11.8, 3.6)
            ctx.moveTo(5.0, 3.6)
            ctx.lineTo(5.5, 2.0)
            ctx.lineTo(8.5, 2.0)
            ctx.lineTo(9.0, 3.6)
            ctx.stroke()
            // Body
            ctx.beginPath()
            ctx.moveTo(3.4, 3.6)
            ctx.lineTo(4.1, 12.0)
            ctx.lineTo(9.9, 12.0)
            ctx.lineTo(10.6, 3.6)
            ctx.stroke()
            // Inner ribs
            ctx.beginPath()
            ctx.moveTo(5.8, 5.8)
            ctx.lineTo(6.0, 9.8)
            ctx.moveTo(8.2, 5.8)
            ctx.lineTo(8.0, 9.8)
            ctx.stroke()
        }
    }

    // Custom botanical CheckBox (eliminates black Basic-style square & washed-out text)
    component FloralCheckBox: CheckBox {
        id: fCheck
        font.pixelSize: 13
        spacing: 8
        indicator: Rectangle {
            implicitWidth: 20
            implicitHeight: 20
            x: fCheck.leftPadding
            y: parent.height / 2 - height / 2
            radius: 5
            color: fCheck.checked ? root.accentPink : root.inputBg
            border.color: fCheck.checked ? root.accentHover : (fCheck.hovered ? root.borderRose : root.inputBorder)
            border.width: 1.5

            Canvas {
                anchors.fill: parent
                visible: fCheck.checked
                onVisibleChanged: if (visible) requestPaint()
                onPaint: {
                    let ctx = getContext("2d")
                    ctx.reset()
                    ctx.strokeStyle = "#FFFFFF"
                    ctx.lineWidth = 2.2
                    ctx.lineCap = "round"
                    ctx.lineJoin = "round"
                    ctx.beginPath()
                    ctx.moveTo(5.0, 10.2)
                    ctx.lineTo(8.5, 13.8)
                    ctx.lineTo(15.2, 6.2)
                    ctx.stroke()
                }
            }
        }
        contentItem: Label {
            text: fCheck.text
            font: fCheck.font
            color: fCheck.enabled ? root.textPlum : root.textMuted
            verticalAlignment: Text.AlignVCenter
            leftPadding: fCheck.indicator.width + fCheck.spacing
        }
    }

    // Reusable photo component with real image, placeholder, click-to-attach, delete badge & lightbox
    component PhotoSlot: Item {
        id: photoSlotRoot
        property string imagePath: ""
        property string itemTitle: "Фото"
        property string entityKind: ""
        property string entityKey: ""
        property int labelSize: 10
        property bool interactive: entityKind.length > 0 && entityKey.length > 0

        signal photoChanged(string newRelPath)

        readonly property string resolvedUrl: {
            if (ShopBridge === null) return ""
            return ShopBridge.resolveImageUrl(imagePath)
        }

        function openLightbox() {
            if (photoSlotRoot.resolvedUrl.length > 0) {
                root.lightboxImageUrl = photoSlotRoot.resolvedUrl
                root.lightboxTitle = photoSlotRoot.itemTitle
                root.lightboxEntityKind = photoSlotRoot.interactive ? photoSlotRoot.entityKind : ""
                root.lightboxEntityKey = photoSlotRoot.interactive ? photoSlotRoot.entityKey : ""
                root.lightboxSlotRef = photoSlotRoot
                photoLightboxPopup.open()
            }
        }

        function deleteAttachedPhoto() {
            if (!photoSlotRoot.interactive || ShopBridge === null) return
            if (ShopBridge.removeImage(photoSlotRoot.entityKind, photoSlotRoot.entityKey)) {
                photoSlotRoot.imagePath = ""
                photoSlotRoot.photoChanged("")
            }
        }

        Rectangle {
            anchors.fill: parent
            radius: 8
            color: photoImg.visible ? "#FFFFFF" : root.accentSoftBg
        }

        Item {
            anchors.fill: parent
            anchors.margins: 2
            clip: true

            Image {
                id: photoImg
                anchors.fill: parent
                source: photoSlotRoot.resolvedUrl
                fillMode: Image.PreserveAspectFit
                smooth: true
                mipmap: true
                visible: photoSlotRoot.resolvedUrl.length > 0 && status === Image.Ready
            }
        }

        Rectangle {
            anchors.fill: parent
            radius: 8
            color: "transparent"
            border.color: (photoMouse.containsMouse || deleteBadgeMouse.containsMouse) ? root.accentPink : root.borderSoft
            border.width: (photoMouse.containsMouse || deleteBadgeMouse.containsMouse) ? 1.5 : 1
        }

        Label {
            anchors.centerIn: parent
            visible: !photoImg.visible
            text: "Фото"
            color: root.textMuted
            font.pixelSize: photoSlotRoot.labelSize
        }

        Timer {
            id: hoverPreviewTimer
            interval: 550
            onTriggered: {
                if (photoSlotRoot.resolvedUrl.length > 0 && photoMouse.containsMouse && !deleteBadgeMouse.containsMouse) {
                    photoSlotRoot.openLightbox()
                }
            }
        }

        MouseArea {
            id: photoMouse
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            cursorShape: photoSlotRoot.interactive ? Qt.PointingHandCursor : (photoSlotRoot.resolvedUrl.length > 0 ? Qt.PointingHandCursor : Qt.ArrowCursor)

            onEntered: {
                if (photoSlotRoot.resolvedUrl.length > 0) hoverPreviewTimer.restart()
            }
            onExited: hoverPreviewTimer.stop()
            onClicked: function(mouse) {
                hoverPreviewTimer.stop()
                if (mouse.button === Qt.RightButton && photoSlotRoot.resolvedUrl.length > 0) {
                    photoSlotRoot.openLightbox()
                    return
                }
                if (photoSlotRoot.interactive && ShopBridge !== null) {
                    let savedRel = ShopBridge.pickAndAttachImage(photoSlotRoot.entityKind, photoSlotRoot.entityKey)
                    if (savedRel.length > 0) {
                        photoSlotRoot.imagePath = savedRel
                        photoSlotRoot.photoChanged(savedRel)
                    }
                } else if (photoSlotRoot.resolvedUrl.length > 0) {
                    photoSlotRoot.openLightbox()
                }
            }
        }

        Rectangle {
            id: deletePhotoBadge
            width: 16
            height: 16
            radius: 8
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.margins: 2
            color: deleteBadgeMouse.containsMouse ? root.warnText : root.floralRose
            border.color: "#FFFFFF"
            border.width: 1
            visible: photoSlotRoot.interactive && photoImg.visible && (photoMouse.containsMouse || deleteBadgeMouse.containsMouse)
            z: 5

            Label {
                anchors.centerIn: parent
                text: "✕"
                color: "#FFFFFF"
                font.pixelSize: 9
                font.bold: true
            }

            MouseArea {
                id: deleteBadgeMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: function(mouse) {
                    mouse.accepted = true
                    hoverPreviewTimer.stop()
                    photoSlotRoot.deleteAttachedPhoto()
                }
            }
        }
    }

    component FloralTextField: TextField {
        color: root.textPlum
        placeholderTextColor: root.textMuted
        selectByMouse: true
        font.pixelSize: 13
        background: Rectangle {
            radius: 7
            color: parent.enabled ? root.inputBg : "#EAEBDE"
            border.color: parent.activeFocus ? root.accentPink : root.inputBorder
            border.width: parent.activeFocus ? 2 : 1
        }
    }

    component FloralComboBox: ComboBox {
        id: floralCombo
        property string placeholderText: ""
        signal itemPicked(var item)
        font.pixelSize: 13
        implicitHeight: 34
        onModelChanged: {
            if (!editable && count > 0 && (currentIndex < 0 || currentIndex >= count)) {
                currentIndex = 0
            }
        }
        indicator: Item {
            x: floralCombo.width - 28
            y: 0
            width: 28
            height: floralCombo.height
            Canvas {
                anchors.centerIn: parent
                width: 10
                height: 6
                contextType: "2d"
                onPaint: {
                    context.reset()
                    context.moveTo(0, 0)
                    context.lineTo(10, 0)
                    context.lineTo(5, 6)
                    context.closePath()
                    context.fillStyle = root.textPlum
                    context.fill()
                }
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (floralCombo.popup.visible) floralCombo.popup.close()
                    else if (floralCombo.count > 0) floralCombo.popup.open()
                }
            }
        }
        contentItem: TextInput {
            id: comboTextInput
            leftPadding: 10
            rightPadding: 28
            text: {
                if (floralCombo.editable) return floralCombo.editText
                let idx = floralCombo.currentIndex
                let m = floralCombo.model
                let role = floralCombo.textRole
                if (m !== undefined && m !== null && idx >= 0 && idx < m.length) {
                    let cur = m[idx]
                    if (role && cur !== undefined && cur !== null && cur[role] !== undefined) return String(cur[role])
                    if (cur !== undefined && cur !== null) return String(cur)
                }
                return floralCombo.displayText !== "" ? floralCombo.displayText : floralCombo.currentText
            }
            readOnly: !floralCombo.editable
            selectByMouse: floralCombo.editable
            color: root.textPlum
            font: floralCombo.font
            verticalAlignment: Text.AlignVCenter
            onTextEdited: {
                if (floralCombo.editable) {
                    floralCombo.editText = text
                    if (!floralCombo.popup.visible && floralCombo.count > 0) floralCombo.popup.open()
                }
            }
            Label {
                anchors.fill: parent
                leftPadding: comboTextInput.leftPadding
                rightPadding: comboTextInput.rightPadding
                text: floralCombo.placeholderText
                color: root.textMuted
                font: comboTextInput.font
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                visible: floralCombo.editable && comboTextInput.text.length === 0 && floralCombo.placeholderText.length > 0
            }
            MouseArea {
                anchors.fill: parent
                enabled: !floralCombo.editable
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (floralCombo.popup.visible) floralCombo.popup.close()
                    else if (floralCombo.count > 0) floralCombo.popup.open()
                }
            }
        }
        background: Rectangle {
            implicitHeight: 34
            radius: 7
            color: root.inputBg
            border.color: floralCombo.activeFocus ? root.accentPink : root.inputBorder
            border.width: 1
        }
        popup: Popup {
            y: floralCombo.height + 2
            width: floralCombo.width
            z: 1000
            height: Math.min(comboListView.contentHeight + 8, 240)
            padding: 4
            contentItem: ListView {
                id: comboListView
                clip: true
                implicitHeight: contentHeight
                model: floralCombo.delegateModel
                currentIndex: floralCombo.highlightedIndex
                ScrollIndicator.vertical: ScrollIndicator {}
            }
            background: Rectangle {
                color: root.cardBg
                radius: 8
                border.color: root.borderRose
                border.width: 1
            }
        }
        delegate: ItemDelegate {
            id: comboDelegate
            required property var modelData
            required property int index
            width: ListView.view ? ListView.view.width : floralCombo.width
            height: 32
            highlighted: floralCombo.highlightedIndex === index
            onClicked: {
                let pickedItem = comboDelegate.modelData
                floralCombo.currentIndex = index
                if (floralCombo.editable) {
                    let role = floralCombo.textRole
                    let val = (role && pickedItem !== undefined && pickedItem !== null && pickedItem[role] !== undefined)
                              ? String(pickedItem[role])
                              : (pickedItem !== undefined && pickedItem !== null ? String(pickedItem) : "")
                    floralCombo.editText = val
                    comboTextInput.text = val
                }
                floralCombo.itemPicked(pickedItem)
                floralCombo.activated(index)
                floralCombo.popup.close()
            }
            contentItem: Label {
                text: {
                    let role = floralCombo.textRole
                    if (role && comboDelegate.modelData !== undefined && comboDelegate.modelData !== null && comboDelegate.modelData[role] !== undefined) {
                        return String(comboDelegate.modelData[role])
                    }
                    if (comboDelegate.modelData !== undefined && comboDelegate.modelData !== null) {
                        return String(comboDelegate.modelData)
                    }
                    return ""
                }
                color: root.textPlum
                font: floralCombo.font
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }
            background: Rectangle {
                radius: 5
                color: comboDelegate.highlighted ? root.cardPowder : (comboDelegate.hovered ? root.accentSoftBg : "transparent")
            }
        }
    }

    // Editable numeric stepper with visible pencil hint ("click to type number directly")
    component FloralSpinBox: Rectangle {
        id: floralSpin
        property int from: 1
        property int to: 1000
        property int value: 1
        property int stepSize: 1
        property bool accentBorder: false
        signal valueModified(int newVal)

        implicitHeight: 34
        implicitWidth: 118
        radius: 7
        color: root.inputBg
        border.color: spinTextInput.activeFocus ? root.accentPink : (accentBorder ? root.borderRose : root.inputBorder)
        border.width: spinTextInput.activeFocus ? 2 : 1

        function clampVal(v) {
            if (isNaN(v)) return floralSpin.from
            return Math.max(floralSpin.from, Math.min(floralSpin.to, v))
        }

        function decValue() {
            let nextV = clampVal(floralSpin.value - floralSpin.stepSize)
            floralSpin.value = nextV
            spinTextInput.text = String(nextV)
            floralSpin.valueModified(nextV)
        }

        function incValue() {
            let nextV = clampVal(floralSpin.value + floralSpin.stepSize)
            floralSpin.value = nextV
            spinTextInput.text = String(nextV)
            floralSpin.valueModified(nextV)
        }

        onValueChanged: {
            let c = clampVal(value)
            if (c !== value) {
                value = c
                return
            }
            if (!spinTextInput.activeFocus) {
                spinTextInput.text = String(c)
            }
        }

        RowLayout {
            anchors.fill: parent
            anchors.margins: 2
            spacing: 2

            Rectangle {
                Layout.preferredWidth: 24
                Layout.fillHeight: true
                radius: 5
                color: decMouse.pressed ? root.cardMelon : (decMouse.containsMouse ? root.cardPowder : root.accentSoftBg)
                border.color: root.borderSoft
                border.width: 1
                Label {
                    anchors.centerIn: parent
                    text: "−"
                    color: root.textPlum
                    font.pixelSize: 14
                    font.bold: true
                }
                MouseArea {
                    id: decMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        spinTextInput.focus = false
                        floralSpin.decValue()
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                TextInput {
                    id: spinTextInput
                    anchors.fill: parent
                    rightPadding: 14
                    leftPadding: 4
                    horizontalAlignment: TextInput.AlignHCenter
                    verticalAlignment: TextInput.AlignVCenter
                    color: root.textPlum
                    font.pixelSize: 13
                    font.bold: floralSpin.accentBorder
                    selectByMouse: true
                    text: String(floralSpin.value)
                    validator: IntValidator { bottom: floralSpin.from; top: floralSpin.to }

                    onTextEdited: {
                        let n = parseInt(text, 10)
                        if (!isNaN(n)) floralSpin.value = floralSpin.clampVal(n)
                    }
                    onEditingFinished: {
                        let n = parseInt(text, 10)
                        let c = floralSpin.clampVal(n)
                        floralSpin.value = c
                        text = String(c)
                        floralSpin.valueModified(c)
                    }
                }

                PencilIcon {
                    anchors.right: parent.right
                    anchors.rightMargin: 3
                    anchors.verticalCenter: parent.verticalCenter
                    iconColor: spinTextInput.activeFocus ? root.accentPink : root.textMuted
                    opacity: spinTextInput.activeFocus ? 0.95 : 0.65
                }
            }

            Rectangle {
                Layout.preferredWidth: 24
                Layout.fillHeight: true
                radius: 5
                color: incMouse.pressed ? root.cardMelon : (incMouse.containsMouse ? root.cardPowder : root.accentSoftBg)
                border.color: root.borderSoft
                border.width: 1
                Label {
                    anchors.centerIn: parent
                    text: "+"
                    color: root.textPlum
                    font.pixelSize: 14
                    font.bold: true
                }
                MouseArea {
                    id: incMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        spinTextInput.focus = false
                        floralSpin.incValue()
                    }
                }
            }
        }
    }

    component FloralButton: Button {
        id: floralBtn
        property bool primaryAccent: false
        property bool softAccent: false
        property bool dangerAccent: false
        font.pixelSize: 13
        font.bold: primaryAccent
        implicitHeight: 34
        implicitWidth: Math.max(40, btnLabel.implicitWidth + 24)
        contentItem: Label {
            id: btnLabel
            text: floralBtn.text
            font: floralBtn.font
            color: floralBtn.primaryAccent ? "#FFFFFF" : (floralBtn.dangerAccent ? root.warnText : root.textPlum)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            implicitHeight: 34
            radius: 7
            color: floralBtn.primaryAccent
                   ? (floralBtn.down ? root.accentHover : (floralBtn.hovered ? root.accentHover : root.accentPink))
                   : (floralBtn.dangerAccent
                      ? (floralBtn.hovered ? "#F3D6D8" : root.warnBg)
                      : (floralBtn.softAccent
                         ? (floralBtn.hovered ? root.cardMelon : root.cardPowder)
                         : (floralBtn.hovered ? root.cardPowder : root.cardLychee)))
            border.color: floralBtn.primaryAccent
                          ? root.accentHover
                          : (floralBtn.dangerAccent ? root.warnBorder : root.borderRose)
            border.width: 1
        }
    }

    // Lightbox Popup for enlarged photo preview
    Popup {
        id: photoLightboxPopup
        modal: true
        anchors.centerIn: parent
        width: 480
        height: 540
        padding: 14

        background: Rectangle {
            color: root.cardBg
            radius: 12
            border.color: root.borderRose
            border.width: 2
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label {
                    text: root.lightboxTitle
                    color: root.textPlum
                    font.pixelSize: 15
                    font.bold: true
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                FloralButton {
                    text: "Удалить фото"
                    dangerAccent: true
                    visible: root.lightboxEntityKind.length > 0 && root.lightboxEntityKey.length > 0 && root.lightboxImageUrl.length > 0
                    onClicked: {
                        if (root.lightboxSlotRef) root.lightboxSlotRef.deleteAttachedPhoto()
                        else if (ShopBridge !== null) ShopBridge.removeImage(root.lightboxEntityKind, root.lightboxEntityKey)
                        photoLightboxPopup.close()
                    }
                }
                FloralButton {
                    text: "✕"
                    implicitWidth: 32
                    implicitHeight: 32
                    onClicked: photoLightboxPopup.close()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 10
                color: "#FFFFFF"
                border.color: root.borderSoft
                border.width: 1
                clip: true

                Image {
                    anchors.fill: parent
                    anchors.margins: 10
                    source: root.lightboxImageUrl
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    mipmap: true
                }
            }
        }
    }

    // QR Label / Receipt Preview & Print Modal (for Products/Bouquets & Client Orders)
    Popup {
        id: qrLabelDialog
        modal: true
        anchors.centerIn: parent
        width: 430
        height: 495
        padding: 18

        property string modalHeading: "QR-бирка"
        property string itemTitle: ""
        property string itemSubtitle: ""
        property string payloadText: ""
        property string qrImageUrl: ""
        property string targetKind: "product" // "product" | "order"
        property string targetSku: ""
        property int targetOrderId: -1

        function openForProduct(sku) {
            if (ShopBridge === null) return
            let res = ShopBridge.generateProductQrLabel(sku)
            if (!res || !res.ok) return
            modalHeading = "QR-бирка и памятка по уходу"
            targetKind = "product"
            targetSku = res.sku || sku
            targetOrderId = -1
            itemTitle = (res.title || "") + " (" + (res.priceText || "") + ")"
            itemSubtitle = res.subtitle || ""
            payloadText = res.payloadText || ""
            qrImageUrl = res.imageUrl || ""
            open()
        }

        function openForOrder(orderId) {
            if (ShopBridge === null) return
            let res = ShopBridge.generateOrderQrReceipt(orderId)
            if (!res || !res.ok) return
            modalHeading = "QR-квитанция заказа"
            targetKind = "order"
            targetSku = ""
            targetOrderId = orderId
            itemTitle = res.title || ""
            itemSubtitle = res.subtitle || ""
            payloadText = res.payloadText || ""
            qrImageUrl = res.imageUrl || ""
            open()
        }

        background: Rectangle {
            color: root.cardBg
            radius: 14
            border.color: root.borderRose
            border.width: 2
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: qrLabelDialog.modalHeading
                    color: root.textPlum
                    font.pixelSize: 16
                    font.bold: true
                    Layout.fillWidth: true
                }
                FloralButton {
                    text: "✕"
                    implicitWidth: 32
                    implicitHeight: 32
                    onClicked: qrLabelDialog.close()
                }
            }

            Label {
                text: qrLabelDialog.itemTitle
                color: root.textPlum
                font.pixelSize: 14
                font.bold: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            Label {
                text: qrLabelDialog.itemSubtitle
                color: root.textMuted
                font.pixelSize: 12
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 230
                Layout.preferredHeight: 230
                radius: 12
                color: "#FFFFFF"
                border.color: root.borderSoft
                border.width: 1.5

                Image {
                    anchors.fill: parent
                    anchors.margins: 10
                    source: qrLabelDialog.qrImageUrl
                    fillMode: Image.PreserveAspectFit
                    smooth: false
                    cache: false
                }
            }

            Label {
                text: qrLabelDialog.payloadText
                color: root.textMuted
                font.pixelSize: 11
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            Item { Layout.fillHeight: true }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                FloralButton {
                    text: "Закрыть"
                    onClicked: qrLabelDialog.close()
                }
                FloralButton {
                    text: "Печать"
                    primaryAccent: true
                    onClicked: {
                        if (ShopBridge === null) return
                        if (qrLabelDialog.targetKind === "product") {
                            ShopBridge.printProductQrLabel(qrLabelDialog.targetSku)
                        } else if (qrLabelDialog.targetOrderId > 0) {
                            ShopBridge.printOrderQrReceipt(qrLabelDialog.targetOrderId)
                        }
                    }
                }
            }
        }
    }

    // Popup menu under "Админ" button
    Popup {
        id: adminMenuPopup
        x: root.width - width - 16
        y: 68
        width: 220
        padding: 8

        background: Rectangle {
            color: root.cardBg
            radius: 10
            border.color: root.borderRose
            border.width: 1
        }

        ColumnLayout {
            width: parent.width
            spacing: 6

            FloralButton {
                text: "Открыть отчёт"
                primaryAccent: true
                Layout.fillWidth: true
                onClicked: root.openAdminDocumentModal("report")
            }

            FloralButton {
                text: "Открыть журнал"
                Layout.fillWidth: true
                onClicked: root.openAdminDocumentModal("log")
            }
        }
    }

    // Modal dialog for report / log output
    Dialog {
        id: adminDocumentDialog
        modal: true
        anchors.centerIn: parent
        width: 860
        height: 620
        padding: 16

        background: Rectangle {
            color: root.cardBg
            radius: 12
            border.color: root.borderRose
            border.width: 2
        }

        header: Rectangle {
            color: root.cardPowder
            radius: 10
            height: 46
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                Label {
                    text: root.adminModalTitle
                    color: root.textPlum
                    font.pixelSize: 15
                    font.bold: true
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                FloralButton {
                    text: "Закрыть"
                    implicitHeight: 30
                    onClicked: adminDocumentDialog.close()
                }
            }
        }

        ScrollView {
            anchors.fill: parent
            clip: true
            TextArea {
                readOnly: true
                wrapMode: TextArea.Wrap
                text: root.adminModalText
                color: root.textPlum
                font.family: "Consolas"
                font.pixelSize: 12
                background: Rectangle {
                    color: root.accentSoftBg
                    radius: 8
                    border.color: root.borderSoft
                    border.width: 1
                }
            }
        }
    }

    // Multi-step supplier wizard & contact editor dialog
    Dialog {
        id: supplierDialog
        modal: true
        anchors.centerIn: parent
        width: 620
        padding: 18

        property bool isEdit: false
        property string originalCompany: ""
        property int wizardStep: 0
        property string creationMode: "preset"
        property var pickedItems: []
        property string pendingCustomItemImage: ""

        function togglePickedItem(itemName, checked) {
            let copy = pickedItems.slice()
            let idx = copy.indexOf(itemName)
            if (checked && idx === -1) copy.push(itemName)
            else if (!checked && idx !== -1) copy.splice(idx, 1)
            pickedItems = copy
        }

        function openForAdd() {
            isEdit = false
            originalCompany = ""
            wizardStep = 0
            creationMode = "preset"
            pickedItems = []
            pendingCustomItemImage = ""
            supLastNameField.text = ""
            supFirstNameField.text = ""
            supMiddleNameField.text = ""
            supPhoneField.text = "+37529"
            supCompanyField.text = ""
            supRequisitesField.text = "УНП "
            supCategoryCombo.currentIndex = 0
            customItemTitleField.text = ""
            customItemPriceField.text = ""
            customItemSpecField.text = ""
            if (presetSupplierCombo.count > 0) presetSupplierCombo.currentIndex = 0
            open()
        }

        function openForEdit(supObj) {
            isEdit = true
            wizardStep = 0
            originalCompany = supObj.company || ""
            let parts = (supObj.contact || "").split(" ")
            supLastNameField.text = parts.length > 0 ? parts[0] : ""
            supFirstNameField.text = parts.length > 1 ? parts[1] : ""
            supMiddleNameField.text = parts.length > 2 ? parts.slice(2).join(" ") : ""
            supPhoneField.text = supObj.phone || ""
            supCompanyField.text = supObj.company || ""
            supRequisitesField.text = supObj.requisites || ""
            open()
        }

        background: Rectangle {
            color: root.cardBg
            radius: 12
            border.color: root.borderRose
            border.width: 2
        }

        header: Rectangle {
            color: root.cardPowder
            radius: 10
            height: 46
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: supplierDialog.isEdit
                          ? "Редактирование контактов поставщика"
                          : (supplierDialog.wizardStep === 0
                             ? "Добавление поставщика (Шаг 1 из 2)"
                             : "Товары категории поставщика (Шаг 2 из 2)")
                    color: root.textPlum
                    font.pixelSize: 15
                    font.bold: true
                }
            }
        }

        ColumnLayout {
            width: parent.width
            spacing: 10

            ColumnLayout {
                visible: supplierDialog.isEdit
                Layout.fillWidth: true
                spacing: 8

                GridLayout {
                    columns: 3
                    columnSpacing: 8
                    Layout.fillWidth: true
                    FloralTextField {
                        text: supLastNameField.text
                        onTextChanged: supLastNameField.text = text
                        placeholderText: "Фамилия *"
                        Layout.fillWidth: true
                    }
                    FloralTextField {
                        text: supFirstNameField.text
                        onTextChanged: supFirstNameField.text = text
                        placeholderText: "Имя"
                        Layout.fillWidth: true
                    }
                    FloralTextField {
                        text: supMiddleNameField.text
                        onTextChanged: supMiddleNameField.text = text
                        placeholderText: "Отчество"
                        Layout.fillWidth: true
                    }
                }
                RowLayout {
                    spacing: 8
                    Layout.fillWidth: true
                    FloralTextField {
                        text: supCompanyField.text
                        onTextChanged: supCompanyField.text = text
                        placeholderText: "Название компании *"
                        Layout.fillWidth: true
                    }
                    FloralTextField {
                        text: supPhoneField.text
                        onTextChanged: supPhoneField.text = text
                        placeholderText: "Телефон"
                        Layout.preferredWidth: 170
                    }
                }
                FloralTextField {
                    text: supRequisitesField.text
                    onTextChanged: supRequisitesField.text = text
                    placeholderText: "Реквизиты / УНП"
                    Layout.fillWidth: true
                }
                Label {
                    text: "Категория поставок закреплена за поставщиком и изменению не подлежит."
                    color: root.textMuted
                    font.pixelSize: 12
                }
            }

            ColumnLayout {
                visible: !supplierDialog.isEdit && supplierDialog.wizardStep === 0
                Layout.fillWidth: true
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    FloralButton {
                        text: "Выбрать из списка"
                        primaryAccent: supplierDialog.creationMode === "preset"
                        Layout.fillWidth: true
                        onClicked: supplierDialog.creationMode = "preset"
                    }
                    FloralButton {
                        text: "Создать самому"
                        primaryAccent: supplierDialog.creationMode === "custom"
                        Layout.fillWidth: true
                        onClicked: supplierDialog.creationMode = "custom"
                    }
                }

                ColumnLayout {
                    visible: supplierDialog.creationMode === "preset"
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        text: "Выберите готового поставщика:"
                        color: root.textPlum
                        font.bold: true
                        font.pixelSize: 13
                    }

                    FloralComboBox {
                        id: presetSupplierCombo
                        Layout.fillWidth: true
                        model: ShopBridge.presetSuppliersList
                        textRole: "company"
                    }

                    Rectangle {
                        id: presetInfoCard
                        Layout.fillWidth: true
                        radius: 8
                        color: root.accentSoftBg
                        border.color: root.borderSoft
                        border.width: 1
                        implicitHeight: presetInfoCol.implicitHeight + 16

                        property var curPreset: (presetSupplierCombo.currentIndex >= 0 && presetSupplierCombo.count > 0)
                                               ? ShopBridge.presetSuppliersList[presetSupplierCombo.currentIndex]
                                               : null

                        ColumnLayout {
                            id: presetInfoCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 8
                            spacing: 3
                            readonly property var activePreset: presetInfoCard.curPreset
                            Label {
                                text: presetInfoCol.activePreset
                                      ? ("Контакт: " + presetInfoCol.activePreset.contact + " | Тел.: " + presetInfoCol.activePreset.phone)
                                      : ""
                                color: root.textPlum
                                font.pixelSize: 12
                            }
                            Label {
                                text: presetInfoCol.activePreset
                                      ? ("Категории: " + presetInfoCol.activePreset.categoriesText + " | Позиций в прайсе: " + presetInfoCol.activePreset.itemsCount)
                                      : ""
                                color: root.textMuted
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }
                    }
                }

                ColumnLayout {
                    visible: supplierDialog.creationMode === "custom"
                    Layout.fillWidth: true
                    spacing: 8

                    GridLayout {
                        columns: 3
                        columnSpacing: 8
                        Layout.fillWidth: true
                        FloralTextField { id: supLastNameField; placeholderText: "Фамилия *"; Layout.fillWidth: true }
                        FloralTextField { id: supFirstNameField; placeholderText: "Имя"; Layout.fillWidth: true }
                        FloralTextField { id: supMiddleNameField; placeholderText: "Отчество"; Layout.fillWidth: true }
                    }

                    RowLayout {
                        spacing: 8
                        Layout.fillWidth: true
                        FloralTextField { id: supCompanyField; placeholderText: "Название компании *"; Layout.fillWidth: true }
                        FloralTextField { id: supPhoneField; placeholderText: "Телефон"; Layout.preferredWidth: 170 }
                    }

                    RowLayout {
                        spacing: 8
                        Layout.fillWidth: true
                        FloralTextField { id: supRequisitesField; placeholderText: "Реквизиты / УНП"; Layout.fillWidth: true }
                        FloralComboBox {
                            id: supCategoryCombo
                            Layout.preferredWidth: 230
                            model: [
                                "Срезанные цветы",
                                "Горшечные и экзотика",
                                "Сухоцветы",
                                "Горшки и вазы",
                                "Уход и грунт",
                                "Упаковка и ленты"
                            ]
                            onCurrentIndexChanged: supplierDialog.pickedItems = []
                        }
                    }
                }
            }

            ColumnLayout {
                visible: !supplierDialog.isEdit && supplierDialog.wizardStep === 1
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: "Категория поставок: " + root.categoryLabel(supCategoryCombo.currentIndex)
                    color: root.textPlum
                    font.bold: true
                    font.pixelSize: 13
                }

                Label {
                    text: "Выберите товары в выбранной категории:"
                    color: root.textMuted
                    font.pixelSize: 12
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 8

                    Repeater {
                        model: root.categoryItemsPool(supCategoryCombo.currentIndex)
                        delegate: FloralCheckBox {
                            id: catItemCheck
                            required property string modelData
                            text: catItemCheck.modelData
                            font.pixelSize: 12
                            checked: supplierDialog.pickedItems.indexOf(catItemCheck.modelData) !== -1
                            onToggled: supplierDialog.togglePickedItem(catItemCheck.modelData, checked)
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    radius: 8
                    color: root.accentSoftBg
                    border.color: root.borderSoft
                    border.width: 1
                    implicitHeight: customItemCol.implicitHeight + 16

                    ColumnLayout {
                        id: customItemCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 8
                        spacing: 6

                        Label {
                            text: "Создать отдельный товар для этого поставщика:"
                            color: root.textPlum
                            font.bold: true
                            font.pixelSize: 12
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            FloralTextField { id: customItemTitleField; Layout.fillWidth: true; placeholderText: "Название нового товара" }
                            FloralTextField { id: customItemPriceField; Layout.preferredWidth: 110; placeholderText: "Цена, BYN" }
                        }

                        FloralTextField {
                            id: customItemSpecField
                            Layout.fillWidth: true
                            placeholderText: "Характеристика (сорт, материал или размер)"
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 6
                Item { Layout.fillWidth: true }

                FloralButton { text: "Отмена"; onClicked: supplierDialog.close() }
                FloralButton {
                    visible: !supplierDialog.isEdit && supplierDialog.wizardStep === 1
                    text: "Назад"
                    onClicked: supplierDialog.wizardStep = 0
                }
                FloralButton {
                    visible: !supplierDialog.isEdit && supplierDialog.wizardStep === 0 && supplierDialog.creationMode === "custom"
                    text: "Далее"
                    primaryAccent: true
                    onClicked: {
                        if (supCompanyField.text.trim().length === 0 || supLastNameField.text.trim().length === 0) {
                            root.showToast("Укажите фамилию и название компании", true)
                            return
                        }
                        supplierDialog.wizardStep = 1
                    }
                }
                FloralButton {
                    visible: supplierDialog.isEdit ||
                             (supplierDialog.wizardStep === 0 && supplierDialog.creationMode === "preset") ||
                             supplierDialog.wizardStep === 1
                    text: supplierDialog.isEdit ? "Сохранить" : "Готово"
                    primaryAccent: true
                    onClicked: {
                        let ok = false
                        if (supplierDialog.isEdit) {
                            ok = ShopBridge.updateSupplier(
                                supplierDialog.originalCompany,
                                supLastNameField.text, supFirstNameField.text, supMiddleNameField.text,
                                supPhoneField.text, supCompanyField.text, supRequisitesField.text
                            )
                        } else if (supplierDialog.wizardStep === 0 && supplierDialog.creationMode === "preset") {
                            if (presetSupplierCombo.currentIndex >= 0 && presetSupplierCombo.count > 0) {
                                let chosenSup = ShopBridge.presetSuppliersList[presetSupplierCombo.currentIndex]
                                ok = ShopBridge.addPresetSupplier(chosenSup.company)
                            }
                        } else {
                            let priceVal = parseFloat(customItemPriceField.text.trim().replace(",", "."))
                            if (isNaN(priceVal)) priceVal = 0.0
                            ok = ShopBridge.createCustomSupplier(
                                supLastNameField.text, supFirstNameField.text, supMiddleNameField.text,
                                supPhoneField.text, supCompanyField.text, supRequisitesField.text,
                                supCategoryCombo.currentIndex, supplierDialog.pickedItems,
                                {
                                    "title": customItemTitleField.text,
                                    "price": priceVal,
                                    "spec": customItemSpecField.text,
                                    "imagePath": supplierDialog.pendingCustomItemImage
                                }
                            )
                        }
                        if (ok) supplierDialog.close()
                    }
                }
            }
        }
    }

    // Secure password-only login dialog (QR login removed per security requirements)
    Popup {
        id: loginDialog
        modal: true
        closePolicy: Popup.NoAutoClose
        anchors.centerIn: parent
        width: 450
        height: 335
        padding: 20

        property string authErrorText: ""

        Overlay.modal: Rectangle {
            color: root.bgMain
            opacity: 1.0
        }

        onOpened: {
            loginPassInput.text = ""
            authErrorText = ""
        }

        background: Rectangle {
            color: root.cardBg
            radius: 14
            border.color: root.borderRose
            border.width: 2
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            Label {
                text: "Вход в систему цветочного магазина"
                color: root.textPlum
                font.pixelSize: 18
                font.bold: true
                Layout.fillWidth: true
            }

            Label {
                text: "Авторизация сотрудника по логину и паролю"
                color: root.textMuted
                font.pixelSize: 12
                Layout.fillWidth: true
            }

            Label {
                text: "Логин:"
                color: root.textPlum
                font.pixelSize: 13
                font.bold: true
            }
            FloralTextField {
                id: loginUserInput
                Layout.fillWidth: true
                placeholderText: "Например: admin"
                onTextChanged: loginDialog.authErrorText = ""
                onAccepted: loginSubmitBtn.clicked()
            }

            Label {
                text: "Пароль:"
                color: root.textPlum
                font.pixelSize: 13
                font.bold: true
            }
            FloralTextField {
                id: loginPassInput
                Layout.fillWidth: true
                echoMode: TextInput.Password
                placeholderText: "Введите пароль"
                onTextChanged: loginDialog.authErrorText = ""
                onAccepted: loginSubmitBtn.clicked()
            }

            Label {
                visible: loginDialog.authErrorText.length > 0
                text: loginDialog.authErrorText
                color: root.warnText
                font.pixelSize: 12
                font.bold: true
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            Item { Layout.fillHeight: true }

            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                FloralButton {
                    id: loginSubmitBtn
                    text: "Войти"
                    primaryAccent: true
                    implicitWidth: 140
                    onClicked: {
                        if (ShopBridge === null) return
                        loginDialog.authErrorText = ""
                        if (!ShopBridge.loginWithPassword(loginUserInput.text, loginPassInput.text)) {
                            loginDialog.authErrorText = "Неверный логин или пароль"
                        } else {
                            loginDialog.authErrorText = ""
                            loginPassInput.text = ""
                        }
                    }
                }
            }
        }
    }

    // Add / Edit Employee Dialog
    Popup {
        id: employeeDialog
        modal: true
        anchors.centerIn: parent
        width: 520
        height: 480
        padding: 18

        property bool isEdit: false
        property string originalLogin: ""

        function openForAdd() {
            if (ShopBridge === null || !ShopBridge.isAdmin) return
            isEdit = false
            originalLogin = ""
            empLastNameField.text = ""
            empFirstNameField.text = ""
            empMiddleNameField.text = ""
            empPhoneField.text = "+37529"
            empPositionField.text = "Флорист"
            empShiftField.text = "09:00-21:00"
            empRoleCombo.currentIndex = 0
            empLoginField.text = ""
            empPasswordField.text = ""
            empChangePassCheck.checked = true
            open()
        }

        function openForEdit(empObj) {
            if (ShopBridge === null || !ShopBridge.isAdmin || !empObj) return
            isEdit = true
            originalLogin = empObj.login || ""
            empLastNameField.text = empObj.lastName || ""
            empFirstNameField.text = empObj.firstName || ""
            empMiddleNameField.text = empObj.middleName || ""
            empPhoneField.text = empObj.phone || ""
            empPositionField.text = empObj.position || ""
            empShiftField.text = empObj.shift || ""
            empRoleCombo.currentIndex = empObj.roleIndex === 1 ? 1 : 0
            empLoginField.text = empObj.login || ""
            empPasswordField.text = ""
            empChangePassCheck.checked = false
            open()
        }

        background: Rectangle {
            color: root.cardBg
            radius: 14
            border.color: root.borderRose
            border.width: 2
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            Label {
                text: employeeDialog.isEdit ? "Редактировать сотрудника" : "Новый сотрудник"
                color: root.textPlum
                font.pixelSize: 18
                font.bold: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                FloralTextField { id: empLastNameField; Layout.fillWidth: true; placeholderText: "Фамилия *" }
                FloralTextField { id: empFirstNameField; Layout.fillWidth: true; placeholderText: "Имя *" }
                FloralTextField { id: empMiddleNameField; Layout.fillWidth: true; placeholderText: "Отчество" }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                FloralTextField { id: empPhoneField; Layout.fillWidth: true; placeholderText: "Телефон" }
                FloralComboBox { id: empRoleCombo; Layout.preferredWidth: 160; model: ["Сотрудник", "Админ"] }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                FloralTextField { id: empPositionField; Layout.fillWidth: true; placeholderText: "Должность" }
                FloralTextField { id: empShiftField; Layout.preferredWidth: 150; placeholderText: "Смена (09:00-21:00)" }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                FloralTextField { id: empLoginField; Layout.fillWidth: true; placeholderText: "Логин *" }
                FloralTextField {
                    id: empPasswordField
                    Layout.fillWidth: true
                    visible: !employeeDialog.isEdit || empChangePassCheck.checked
                    echoMode: TextInput.Password
                    placeholderText: employeeDialog.isEdit ? "Новый пароль *" : "Пароль *"
                }
            }

            FloralCheckBox {
                id: empChangePassCheck
                visible: employeeDialog.isEdit
                text: "Сменить пароль"
                checked: false
            }

            Item { Layout.fillHeight: true }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                FloralButton { text: "Отмена"; onClicked: employeeDialog.close() }
                FloralButton {
                    text: employeeDialog.isEdit ? "Сохранить" : "Создать"
                    primaryAccent: true
                    onClicked: {
                        if (ShopBridge === null) return
                        if (employeeDialog.isEdit) {
                            if (ShopBridge.updateEmployee(
                                    employeeDialog.originalLogin,
                                    empLastNameField.text, empFirstNameField.text, empMiddleNameField.text,
                                    empPhoneField.text, empPositionField.text, empShiftField.text,
                                    empRoleCombo.currentIndex, empLoginField.text,
                                    empChangePassCheck.checked, empPasswordField.text)) {
                                employeeDialog.close()
                            }
                        } else {
                            let created = ShopBridge.addEmployeeWithAuth(
                                empLastNameField.text, empFirstNameField.text, empMiddleNameField.text,
                                empPhoneField.text, empPositionField.text, empShiftField.text,
                                empRoleCombo.currentIndex, empLoginField.text, empPasswordField.text)
                            if (created && created.ok) employeeDialog.close()
                        }
                    }
                }
            }
        }
    }

    // Modal dialog for finalizing bouquet metadata on "Собрать букет"
    Dialog {
        id: assembleBouquetDialog
        modal: true
        anchors.centerIn: parent
        width: 520
        height: 410
        padding: 18

        function openForAssembly() {
            if (ShopBridge === null) return
            let draft = ShopBridge.bouquetDraft || []
            if (draft.length === 0) {
                root.showToast("Добавьте хотя бы один цветок в состав букета", true)
                return
            }
            assembleSkuField.text = ShopBridge.getNextBouquetSku()
            if (assembleTitleInput.text.trim().length === 0 && root.pendingBouquetTitle.length > 0) {
                assembleTitleInput.text = root.pendingBouquetTitle
            }
            if (assembleStyleInput.text.trim().length === 0 && root.pendingBouquetStyle.length > 0) {
                assembleStyleInput.text = root.pendingBouquetStyle
            }
            if (assembleLaborInput.text.trim().length === 0) {
                assembleLaborInput.text = "10"
            }
            open()
        }

        readonly property double laborVal: {
            let v = parseFloat(assembleLaborInput.text.trim().replace(",", "."))
            return isNaN(v) || v < 0 ? 0.0 : v
        }
        readonly property double unitBouquetPrice: root.calcBouquetComponentsTotal() + laborVal

        background: Rectangle {
            color: root.cardBg
            radius: 14
            border.color: root.borderRose
            border.width: 2
        }

        header: Rectangle {
            color: root.cardPowder
            radius: 10
            height: 46
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                Label {
                    text: "Параметры собираемого букета"
                    color: root.textPlum
                    font.pixelSize: 16
                    font.bold: true
                    Layout.fillWidth: true
                }
                Label {
                    text: assembleBouquetDialog.unitBouquetPrice.toFixed(2) + " BYN / шт"
                    color: root.accentPink
                    font.pixelSize: 14
                    font.bold: true
                }
            }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Label { text: "Название букета"; color: root.textMuted; font.pixelSize: 12 }
                    FloralTextField {
                        id: assembleTitleInput
                        Layout.fillWidth: true
                        placeholderText: "Например: Весенний сад"
                    }
                }
                ColumnLayout {
                    Layout.preferredWidth: 135
                    spacing: 3
                    Label { text: "Артикул (SKU)"; color: root.textMuted; font.pixelSize: 12 }
                    FloralTextField {
                        id: assembleSkuField
                        Layout.fillWidth: true
                        placeholderText: "BQ-001"
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Label { text: "Стиль оформления"; color: root.textMuted; font.pixelSize: 12 }
                    FloralTextField {
                        id: assembleStyleInput
                        Layout.fillWidth: true
                        placeholderText: "Авторский / Классический"
                    }
                }
                ColumnLayout {
                    Layout.preferredWidth: 135
                    spacing: 3
                    Label { text: "Работа флориста, BYN"; color: root.textMuted; font.pixelSize: 12 }
                    FloralTextField {
                        id: assembleLaborInput
                        Layout.fillWidth: true
                        placeholderText: "10"
                        text: "10"
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Label {
                    text: "Количество букетов к сборке:"
                    color: root.textPlum
                    font.pixelSize: 13
                    font.bold: true
                }
                FloralSpinBox {
                    id: assembleCountSpin
                    from: 1
                    to: 100
                    value: 1
                    onValueModified: root.refreshRecommendations()
                }
                Item { Layout.fillWidth: true }
            }

            // Live summary & stock verification box inside modal
            Rectangle {
                id: modalSummaryBox
                Layout.fillWidth: true
                radius: 9
                implicitHeight: modalSummaryCol.implicitHeight + 16
                property var modalQ: {
                    let _rev = root.bouquetDraftRevision
                    return root.computeBouquetQuality(assembleCountSpin.value)
                }
                color: modalQ.hasStockShortage ? root.warnBg : root.okBg
                border.color: modalQ.hasStockShortage ? root.warnBorder : root.okBorder
                border.width: 1

                ColumnLayout {
                    id: modalSummaryCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 8
                    spacing: 3
                    Label {
                        text: "Итоговая оценка: " + (assembleBouquetDialog.unitBouquetPrice * assembleCountSpin.value).toFixed(2) +
                              " BYN (" + assembleCountSpin.value + " шт. × " + assembleBouquetDialog.unitBouquetPrice.toFixed(2) + " BYN)"
                        color: root.textPlum
                        font.pixelSize: 13
                        font.bold: true
                        Layout.fillWidth: true
                    }
                    Label {
                        text: modalSummaryBox.modalQ.hasStockShortage
                              ? ("Нехватка «" + modalSummaryBox.modalQ.bottleneckTitle + "»: доступно на " + modalSummaryBox.modalQ.maxPossibleBouquets + " букет(ов)")
                              : ("Остатков на складе достаточно для сборки " + assembleCountSpin.value + " шт.")
                        color: modalSummaryBox.modalQ.hasStockShortage ? root.warnText : root.okText
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }

            Item { Layout.fillHeight: true }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                FloralButton { text: "Отмена"; onClicked: assembleBouquetDialog.close() }
                FloralButton {
                    text: "Подтвердить сборку"
                    primaryAccent: true
                    onClicked: {
                        let ok = ShopBridge.createBouquet(
                            assembleTitleInput.text,
                            assembleSkuField.text,
                            assembleCountSpin.value,
                            assembleBouquetDialog.laborVal,
                            assembleStyleInput.text
                        )
                        if (ok) {
                            assembleTitleInput.text = ""
                            assembleStyleInput.text = ""
                            assembleLaborInput.text = "10"
                            assembleCountSpin.value = 1
                            root.pendingBouquetTitle = ""
                            root.pendingBouquetStyle = ""
                            assembleBouquetDialog.close()
                        }
                    }
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 12

        // Top navigation bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 50
            radius: 12
            color: root.cardPowder
            border.color: root.borderSoft
            border.width: 1

            RowLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 8

                Repeater {
                    model: [
                        {"title": "Ассортимент", "adminOnly": false},
                        {"title": "Поставщики и закупки", "adminOnly": true},
                        {"title": "Сборка букета", "adminOnly": false},
                        {"title": "Заказы", "adminOnly": false},
                        {"title": "Сотрудники", "adminOnly": true}
                    ]
                    delegate: Rectangle {
                        id: navDelegate
                        required property var modelData
                        required property int index
                        visible: !modelData.adminOnly || (ShopBridge !== null && ShopBridge.isAdmin)
                        Layout.fillWidth: visible
                        Layout.preferredWidth: visible ? 155 : 0
                        Layout.fillHeight: true
                        radius: 8
                        color: root.currentTab === index ? root.accentPink : "transparent"

                        Label {
                            anchors.centerIn: parent
                            text: navDelegate.modelData.title
                            color: root.currentTab === navDelegate.index ? "#FFFFFF" : root.textPlum
                            font.pixelSize: 13
                            font.bold: true
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.currentTab = navDelegate.index
                                if (navDelegate.index === 2) {
                                    root.bouquetDraftRevision += 1
                                    root.refreshRecommendations()
                                } else if (navDelegate.index === 4) {
                                    root.refreshEmployeesList()
                                }
                            }
                        }
                    }
                }

                FloralButton {
                    id: adminTopBtn
                    text: "Админ"
                    visible: ShopBridge !== null && ShopBridge.isAdmin
                    primaryAccent: adminMenuPopup.opened || adminDocumentDialog.visible
                    implicitHeight: 38
                    implicitWidth: 100
                    onClicked: {
                        if (adminMenuPopup.opened) adminMenuPopup.close()
                        else adminMenuPopup.open()
                    }
                }

                FloralButton {
                    id: cartTopBtn
                    text: {
                        let _t = root.cartRevision
                        let items = ShopBridge ? (ShopBridge.cartItems || []) : []
                        let totalQty = 0
                        for (let i = 0; i < items.length; ++i) totalQty += Number(items[i].quantity || 0)
                        return "Корзина (" + totalQty + ")"
                    }
                    primaryAccent: cartDrawerPopup.opened || checkoutModalDialog.visible
                    implicitHeight: 38
                    implicitWidth: 136
                    onClicked: {
                        if (cartDrawerPopup.opened) cartDrawerPopup.close()
                        else cartDrawerPopup.open()
                    }
                }

                FloralButton {
                    id: logoutTopBtn
                    text: "Выйти"
                    visible: ShopBridge !== null && ShopBridge.isAuthenticated
                    implicitHeight: 38
                    implicitWidth: 92
                    onClicked: {
                        if (ShopBridge !== null) ShopBridge.logout()
                    }
                }
            }
        }

        // Cart Popup
        Popup {
            id: cartDrawerPopup
            modal: true
            anchors.centerIn: parent
            width: Math.min(root.width - 60, 780)
            height: Math.min(root.height - 60, 720)
            padding: 16

            background: Rectangle {
                color: root.cardBg
                radius: 16
                border.color: root.borderRose
                border.width: 2
            }

            ColumnLayout {
                anchors.fill: parent
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: "Корзина"
                        color: root.textPlum
                        font.pixelSize: 20
                        font.bold: true
                        Layout.fillWidth: true
                    }
                    FloralButton { text: "Очистить"; onClicked: ShopBridge.clearCart() }
                    FloralButton { text: "✕"; implicitWidth: 34; implicitHeight: 34; onClicked: cartDrawerPopup.close() }
                }

                ListView {
                    id: popupCartListView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 8
                    model: ShopBridge.cartItems

                    delegate: Rectangle {
                        id: pCartRow
                        required property var modelData
                        width: popupCartListView.width
                        height: 82
                        radius: 12
                        color: root.accentSoftBg
                        border.color: root.borderSoft
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 12

                            PhotoSlot {
                                Layout.preferredWidth: 60
                                Layout.preferredHeight: 60
                                imagePath: pCartRow.modelData.imagePath || ""
                                itemTitle: pCartRow.modelData.title
                                entityKind: "catalog"
                                entityKey: pCartRow.modelData.sku
                                labelSize: 10
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                Label {
                                    text: pCartRow.modelData.title
                                    color: root.textPlum
                                    font.pixelSize: 14
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                FloralSpinBox {
                                    from: 0
                                    to: 999999
                                    value: Number(pCartRow.modelData.quantity)
                                    implicitWidth: 122
                                    implicitHeight: 32
                                    onValueModified: function(nextQ) {
                                        if (nextQ <= 0) ShopBridge.removeFromCart(pCartRow.modelData.sku)
                                        else ShopBridge.updateCartQuantity(pCartRow.modelData.sku, nextQ)
                                    }
                                }
                            }

                            ColumnLayout {
                                spacing: 2
                                Label {
                                    text: Number(pCartRow.modelData.lineTotal).toFixed(2) + " BYN"
                                    color: root.accentPink
                                    font.pixelSize: 15
                                    font.bold: true
                                    Layout.alignment: Qt.AlignRight
                                }
                                Label {
                                    text: Number(pCartRow.modelData.unitPrice).toFixed(2) + " BYN / шт"
                                    color: root.textMuted
                                    font.pixelSize: 11
                                    Layout.alignment: Qt.AlignRight
                                }
                            }

                            Rectangle {
                                Layout.preferredWidth: 34
                                Layout.preferredHeight: 34
                                radius: 7
                                color: cartDelMouse.containsMouse ? "#F3D6D8" : root.warnBg
                                border.color: root.warnBorder
                                border.width: 1
                                TrashIcon { anchors.centerIn: parent; iconColor: root.warnText }
                                MouseArea {
                                    id: cartDelMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: ShopBridge.removeFromCart(pCartRow.modelData.sku)
                                }
                            }
                        }
                    }
                }

                // "Добавляют к заказу" strip
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 126
                    radius: 12
                    color: root.cardLychee
                    border.color: root.borderSoft
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 6

                        Label {
                            text: "Добавляют к заказу"
                            color: root.textPlum
                            font.pixelSize: 14
                            font.bold: true
                        }

                        ListView {
                            id: addOnAccessoriesView
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            orientation: ListView.Horizontal
                            spacing: 8
                            clip: true
                            model: root.calcAccessories()

                            delegate: Rectangle {
                                id: accCard
                                required property var modelData
                                width: 220
                                height: addOnAccessoriesView.height
                                radius: 10
                                color: root.cardBg
                                border.color: root.borderSoft
                                border.width: 1

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 8

                                    PhotoSlot {
                                        Layout.preferredWidth: 48
                                        Layout.preferredHeight: 48
                                        imagePath: accCard.modelData.imagePath || ""
                                        itemTitle: accCard.modelData.title
                                        entityKind: "catalog"
                                        entityKey: accCard.modelData.sku
                                        labelSize: 9
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Label {
                                            text: accCard.modelData.title
                                            color: root.textPlum
                                            font.pixelSize: 12
                                            font.bold: true
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            text: Number(accCard.modelData.price).toFixed(2) + " BYN"
                                            color: root.textMuted
                                            font.pixelSize: 12
                                        }
                                    }

                                    FloralButton {
                                        text: "+"
                                        primaryAccent: true
                                        implicitWidth: 36
                                        implicitHeight: 36
                                        onClicked: ShopBridge.addToCart(accCard.modelData.sku, 1)
                                    }
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    ColumnLayout {
                        spacing: 0
                        Label { text: "К оплате"; color: root.textMuted; font.pixelSize: 12 }
                        Label {
                            text: Number(root.calcCartTotal()).toFixed(2) + " BYN"
                            color: root.textPlum
                            font.pixelSize: 18
                            font.bold: true
                        }
                    }
                    Item { Layout.fillWidth: true }
                    FloralButton {
                        text: "К оформлению"
                        primaryAccent: true
                        enabled: (ShopBridge.cartItems || []).length > 0
                        implicitHeight: 42
                        implicitWidth: 180
                        onClicked: {
                            cartDrawerPopup.close()
                            checkoutModalDialog.open()
                        }
                    }
                }
            }
        }

        // Checkout Modal Dialog (with custom botanical FloralCheckBox!)
        Dialog {
            id: checkoutModalDialog
            modal: true
            anchors.centerIn: parent
            width: 540
            height: 295
            padding: 18

            background: Rectangle {
                color: root.cardBg
                radius: 14
                border.color: root.borderRose
                border.width: 2
            }

            header: Rectangle {
                color: root.cardPowder
                radius: 10
                height: 46
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    Label {
                        text: "Оформление заказа"
                        color: root.textPlum
                        font.pixelSize: 16
                        font.bold: true
                        Layout.fillWidth: true
                    }
                    Label {
                        text: Number(root.calcCartTotal()).toFixed(2) + " BYN"
                        color: root.accentPink
                        font.pixelSize: 15
                        font.bold: true
                    }
                }
            }

            ColumnLayout {
                width: parent.width
                spacing: 10

                FloralTextField {
                    id: clientNameInput
                    Layout.fillWidth: true
                    placeholderText: "ФИО клиента *"
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    FloralTextField {
                        id: clientPhoneInput
                        Layout.fillWidth: true
                        placeholderText: "Телефон клиента *"
                    }
                    FloralTextField {
                        id: execDateInput
                        Layout.preferredWidth: 125
                        placeholderText: "ГГГГ-ММ-ДД"
                        text: Qt.formatDate(new Date(), "yyyy-MM-dd")
                    }
                    FloralTextField {
                        id: deliveryTimeInput
                        Layout.preferredWidth: 90
                        placeholderText: "ЧЧ:ММ"
                        text: "18:00"
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    FloralCheckBox {
                        id: deliveryCheckBox
                        text: "Доставка"
                        checked: true
                        onCheckedChanged: {
                            if (!checked) addressInput.text = ""
                        }
                    }
                    FloralTextField {
                        id: addressInput
                        Layout.fillWidth: true
                        enabled: deliveryCheckBox.checked
                        placeholderText: "Адрес доставки"
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Item { Layout.fillWidth: true }
                    FloralButton { text: "Отмена"; onClicked: checkoutModalDialog.close() }
                    FloralButton {
                        text: "Подтвердить заказ"
                        primaryAccent: true
                        onClicked: {
                            if (ShopBridge.checkoutCart(
                                    clientNameInput.text, clientPhoneInput.text,
                                    execDateInput.text, deliveryTimeInput.text,
                                    deliveryCheckBox.checked, addressInput.text)) {
                                clientNameInput.text = ""
                                clientPhoneInput.text = ""
                                addressInput.text = ""
                                checkoutModalDialog.close()
                            }
                        }
                    }
                }
            }
        }

        // Toast notification banner
        Rectangle {
            Layout.fillWidth: true
            visible: root.toastMessage.length > 0
            Layout.preferredHeight: visible ? 38 : 0
            radius: 8
            color: root.toastIsError ? root.warnBg : root.okBg
            border.color: root.toastIsError ? root.warnBorder : root.okBorder
            border.width: 1

            Label {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 14
                text: root.toastMessage
                color: root.toastIsError ? root.warnText : root.okText
                font.pixelSize: 13
                font.bold: true
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.currentTab

            // =================================================================
            // TAB 0: Ассортимент (clearly labeled Stock vs Cart, pencil hints, trash remove, QR care label)
            // =================================================================
            ColumnLayout {
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Label {
                        text: "Каталог ассортимента"
                        color: root.textPlum
                        font.pixelSize: 18
                        font.bold: true
                    }

                    FloralTextField {
                        id: catalogSearchInput
                        Layout.fillWidth: true
                        placeholderText: "Поиск по названию или артикулу..."
                        onTextChanged: root.searchQuery = text
                    }

                    FloralComboBox {
                        id: categoryFilterCombo
                        Layout.preferredWidth: 220
                        model: [
                            "Все категории",
                            "Срезанные цветы",
                            "Горшечные и экзотика",
                            "Сухоцветы",
                            "Горшки и вазы",
                            "Уход и грунт",
                            "Упаковка и ленты"
                        ]
                        onCurrentIndexChanged: root.selectedCategoryFilter = currentIndex - 1
                    }

                    FloralButton {
                        text: "Сбросить"
                        onClicked: {
                            catalogSearchInput.text = ""
                            categoryFilterCombo.currentIndex = 0
                            root.searchQuery = ""
                            root.selectedCategoryFilter = -1
                        }
                    }
                }

                ListView {
                    id: catalogListView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 8

                    model: {
                        let raw = ShopBridge.catalogItems
                        let res = []
                        let q = root.searchQuery.trim().toLowerCase()
                        for (let i = 0; i < raw.length; ++i) {
                            let item = raw[i]
                            if (root.selectedCategoryFilter >= 0 && item.category !== root.selectedCategoryFilter) continue
                            if (q.length > 0) {
                                let hay = (item.title + " " + item.sku + " " + item.spec).toLowerCase()
                                if (hay.indexOf(q) === -1) continue
                            }
                            res.push(item)
                        }
                        return res
                    }

                    delegate: Rectangle {
                        id: catalogDelegate
                        required property var modelData
                        width: catalogListView.width
                        height: 82
                        radius: 10
                        color: root.cardBg
                        border.color: root.borderSoft
                        border.width: 1

                        readonly property int inCartQty: {
                            let items = ShopBridge.cartItems || []
                            for (let i = 0; i < items.length; ++i) {
                                if (items[i].sku === catalogDelegate.modelData.sku) {
                                    return Number(items[i].quantity)
                                }
                            }
                            return 0
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 12

                            PhotoSlot {
                                Layout.preferredWidth: 58
                                Layout.preferredHeight: 58
                                imagePath: catalogDelegate.modelData.imagePath || ""
                                itemTitle: catalogDelegate.modelData.title + " [" + catalogDelegate.modelData.sku + "]"
                                entityKind: "catalog"
                                entityKey: catalogDelegate.modelData.sku
                                labelSize: 11
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                spacing: 3

                                Label {
                                    text: catalogDelegate.modelData.title + " [" + catalogDelegate.modelData.sku + "] — " + root.categoryLabel(catalogDelegate.modelData.category)
                                    color: root.textPlum
                                    font.pixelSize: 14
                                    font.bold: true
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }

                                Label {
                                    text: catalogDelegate.modelData.spec
                                    color: root.textMuted
                                    font.pixelSize: 12
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            Label {
                                text: Number(catalogDelegate.modelData.price).toFixed(2) + " BYN"
                                color: root.accentPink
                                font.pixelSize: 14
                                font.bold: true
                                Layout.fillWidth: false
                                Layout.minimumWidth: 84
                                Layout.preferredWidth: 84
                                Layout.maximumWidth: 84
                                horizontalAlignment: Text.AlignRight
                            }

                            // Clearly labeled STOCK block with editable pencil hint
                            ColumnLayout {
                                Layout.fillWidth: false
                                Layout.minimumWidth: 114
                                Layout.preferredWidth: 114
                                Layout.maximumWidth: 114
                                spacing: 2
                                Label {
                                    text: "На складе, шт."
                                    color: root.textMuted
                                    font.pixelSize: 10
                                    font.bold: true
                                    Layout.alignment: Qt.AlignHCenter
                                }
                                FloralSpinBox {
                                    from: 0
                                    to: 999999
                                    value: Number(catalogDelegate.modelData.stock)
                                    Layout.fillWidth: true
                                    implicitWidth: 114
                                    implicitHeight: 32
                                    onValueModified: function(nextStock) {
                                        if (nextStock !== Number(catalogDelegate.modelData.stock)) {
                                            ShopBridge.setItemStock(catalogDelegate.modelData.sku, nextStock)
                                        }
                                    }
                                }
                            }

                            // Subtle vertical divider separating warehouse stock from shopping cart
                            Rectangle {
                                Layout.fillWidth: false
                                Layout.preferredWidth: 1
                                Layout.preferredHeight: 44
                                color: root.borderSoft
                            }

                            // Clearly labeled CART block (fixed width for crisp vertical column alignment across all rows)
                            ColumnLayout {
                                Layout.fillWidth: false
                                Layout.minimumWidth: 228
                                Layout.preferredWidth: 228
                                Layout.maximumWidth: 228
                                spacing: 2
                                Label {
                                    text: catalogDelegate.inCartQty > 0 ? "В корзине, шт." : "Добавить в корзину"
                                    color: catalogDelegate.inCartQty > 0 ? root.accentPink : root.textMuted
                                    font.pixelSize: 10
                                    font.bold: true
                                    Layout.alignment: Qt.AlignHCenter
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    // State A: Not in cart yet
                                    FloralSpinBox {
                                        id: batchBuySpin
                                        visible: catalogDelegate.inCartQty === 0
                                        from: 1
                                        to: Math.max(1, Number(catalogDelegate.modelData.stock))
                                        value: 1
                                        implicitWidth: 104
                                        implicitHeight: 32
                                    }

                                    FloralButton {
                                        visible: catalogDelegate.inCartQty === 0
                                        text: batchBuySpin.value > 1 ? ("В корзину (" + batchBuySpin.value + ")") : "В корзину"
                                        primaryAccent: true
                                        implicitHeight: 32
                                        Layout.fillWidth: true
                                        enabled: Number(catalogDelegate.modelData.stock) > 0
                                        onClicked: {
                                            ShopBridge.addToCart(catalogDelegate.modelData.sku, batchBuySpin.value)
                                            batchBuySpin.value = 1
                                        }
                                    }

                                    // State B: Already in cart -> single editable stepper with pencil + trash remove button
                                    FloralSpinBox {
                                        visible: catalogDelegate.inCartQty > 0
                                        from: 0
                                        to: Math.max(1, Number(catalogDelegate.modelData.stock))
                                        value: catalogDelegate.inCartQty
                                        accentBorder: true
                                        Layout.fillWidth: true
                                        implicitHeight: 32
                                        onValueModified: function(nextQ) {
                                            if (nextQ <= 0) ShopBridge.removeFromCart(catalogDelegate.modelData.sku)
                                            else ShopBridge.updateCartQuantity(catalogDelegate.modelData.sku, nextQ)
                                        }
                                    }

                                    Rectangle {
                                        visible: catalogDelegate.inCartQty > 0
                                        Layout.preferredWidth: 34
                                        Layout.preferredHeight: 32
                                        radius: 7
                                        color: catTrashMouse.containsMouse ? "#F3D6D8" : root.warnBg
                                        border.color: root.warnBorder
                                        border.width: 1
                                        TrashIcon {
                                            anchors.centerIn: parent
                                            iconColor: root.warnText
                                        }
                                        MouseArea {
                                            id: catTrashMouse
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: ShopBridge.removeFromCart(catalogDelegate.modelData.sku)
                                        }
                                    }
                                }
                            }

                            FloralButton {
                                text: "QR"
                                softAccent: true
                                implicitWidth: 48
                                implicitHeight: 32
                                onClicked: qrLabelDialog.openForProduct(catalogDelegate.modelData.sku)
                            }

                            FloralButton {
                                text: "Удалить"
                                dangerAccent: true
                                implicitHeight: 32
                                visible: ShopBridge !== null && ShopBridge.isAdmin
                                onClicked: ShopBridge.removeCatalogItem(catalogDelegate.modelData.sku)
                            }
                        }
                    }
                }
            }

            // =================================================================
            // TAB 1: Поставщики и закупки (Admin only)
            // =================================================================
            RowLayout {
                id: suppliersTabRow
                spacing: 14

                property string currentSupplierTitle: {
                    let act = ShopBridge.getActiveSupplierCompany()
                    if (act && act.length > 0) return act
                    let sups = ShopBridge.suppliersList
                    if (sups && sups.length > 0) return sups[0].company
                    return "не выбран"
                }

                Connections {
                    target: ShopBridge
                    function onSupplierSelectionChanged() {
                        let act = ShopBridge.getActiveSupplierCompany()
                        if (act && act.length > 0) suppliersTabRow.currentSupplierTitle = act
                        supplierPriceCombo.model = ShopBridge.selectedSupplierItems
                        if (supplierPriceCombo.count > 0) supplierPriceCombo.currentIndex = 0
                    }
                    function onDataChanged() {
                        let act = ShopBridge.getActiveSupplierCompany()
                        if (act && act.length > 0) suppliersTabRow.currentSupplierTitle = act
                    }
                }

                Rectangle {
                    Layout.preferredWidth: 540
                    Layout.minimumWidth: 480
                    Layout.fillHeight: true
                    radius: 12
                    color: root.cardBg
                    border.color: root.borderSoft
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                text: "Поставщики"
                                color: root.textPlum
                                font.pixelSize: 16
                                font.bold: true
                                Layout.fillWidth: true
                            }
                            FloralButton {
                                text: "+ Добавить"
                                primaryAccent: true
                                onClicked: supplierDialog.openForAdd()
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Label { text: "Фильтр по типу товара:"; color: root.textMuted; font.pixelSize: 12 }
                            FloralComboBox {
                                id: supplierCategoryFilterCombo
                                Layout.fillWidth: true
                                model: [
                                    "Все категории",
                                    "Срезанные цветы",
                                    "Горшечные и экзотика",
                                    "Сухоцветы",
                                    "Горшки и вазы",
                                    "Уход и грунт",
                                    "Упаковка и ленты"
                                ]
                                onCurrentIndexChanged: root.supplierCategoryFilter = currentIndex - 1
                            }
                        }

                        ListView {
                            id: suppliersListView
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 7
                            model: {
                                let raw = ShopBridge.suppliersList
                                if (root.supplierCategoryFilter < 0) return raw
                                let filtered = []
                                for (let i = 0; i < raw.length; ++i) {
                                    let sup = raw[i]
                                    let cats = sup.categories || []
                                    if (cats.indexOf(root.supplierCategoryFilter) !== -1) filtered.push(sup)
                                }
                                return filtered
                            }

                            delegate: Rectangle {
                                id: supplierDelegate
                                required property var modelData
                                property bool isSelected: modelData.company === suppliersTabRow.currentSupplierTitle
                                width: suppliersListView.width
                                height: 82
                                radius: 9
                                color: isSelected ? root.cardMelon : root.accentSoftBg
                                border.color: isSelected ? root.accentPink : root.borderSoft
                                border.width: isSelected ? 2 : 1

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 8

                                    PhotoSlot {
                                        Layout.preferredWidth: 48
                                        Layout.preferredHeight: 48
                                        imagePath: supplierDelegate.modelData.imagePath || ""
                                        itemTitle: supplierDelegate.modelData.company
                                        entityKind: "supplier"
                                        entityKey: supplierDelegate.modelData.company
                                        labelSize: 10
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Label {
                                            text: (supplierDelegate.isSelected ? "★ " : "") + supplierDelegate.modelData.company
                                            color: root.textPlum
                                            font.bold: true
                                            font.pixelSize: 14
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            text: supplierDelegate.modelData.contact + " • " + supplierDelegate.modelData.phone
                                            color: root.textMuted
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            text: supplierDelegate.modelData.categoriesText + " | " + supplierDelegate.modelData.requisites
                                            color: root.textMuted
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                    }

                                    FloralButton {
                                        text: supplierDelegate.isSelected ? "Выбран" : "Выбрать"
                                        primaryAccent: supplierDelegate.isSelected
                                        onClicked: {
                                            suppliersTabRow.currentSupplierTitle = supplierDelegate.modelData.company
                                            ShopBridge.selectSupplier(supplierDelegate.modelData.company)
                                        }
                                    }
                                    FloralButton {
                                        text: "Изм."
                                        onClicked: supplierDialog.openForEdit(supplierDelegate.modelData)
                                    }
                                    FloralButton {
                                        text: "✕"
                                        dangerAccent: true
                                        implicitWidth: 34
                                        onClicked: ShopBridge.removeSupplier(supplierDelegate.modelData.company)
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 12
                    color: root.cardBg
                    border.color: root.borderSoft
                    border.width: 1

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10

                        Label {
                            text: "Прайс-лист поставщика: " + suppliersTabRow.currentSupplierTitle
                            color: root.textPlum
                            font.pixelSize: 16
                            font.bold: true
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        RowLayout {
                            id: supplierPriceRow
                            Layout.fillWidth: true
                            spacing: 8

                            property var curPriceItem: (supplierPriceCombo.currentIndex >= 0 && supplierPriceCombo.count > 0 && ShopBridge.selectedSupplierItems.length > supplierPriceCombo.currentIndex)
                                                   ? ShopBridge.selectedSupplierItems[supplierPriceCombo.currentIndex]
                                                   : null

                            PhotoSlot {
                                Layout.preferredWidth: 36
                                Layout.preferredHeight: 36
                                imagePath: supplierPriceRow.curPriceItem ? (supplierPriceRow.curPriceItem.imagePath || "") : ""
                                itemTitle: supplierPriceRow.curPriceItem ? supplierPriceRow.curPriceItem.title : "Товар"
                                entityKind: supplierPriceRow.curPriceItem ? "catalog" : ""
                                entityKey: supplierPriceRow.curPriceItem ? supplierPriceRow.curPriceItem.sku : ""
                                labelSize: 9
                            }

                            FloralComboBox {
                                id: supplierPriceCombo
                                Layout.fillWidth: true
                                model: ShopBridge.selectedSupplierItems
                                textRole: "title"
                            }

                            FloralSpinBox {
                                id: purchaseQtySpin
                                from: 1
                                to: 1000
                                value: 10
                            }

                            FloralButton {
                                text: "В черновик"
                                primaryAccent: true
                                onClicked: {
                                    if (supplierPriceCombo.currentIndex >= 0 && supplierPriceCombo.count > 0) {
                                        let item = ShopBridge.selectedSupplierItems[supplierPriceCombo.currentIndex]
                                        ShopBridge.addSupplierItemToPurchase(item.sku, purchaseQtySpin.value)
                                    }
                                }
                            }
                        }

                        Label {
                            text: "Активные черновики закупок:"
                            color: root.textPlum
                            font.bold: true
                            font.pixelSize: 13
                        }

                        ListView {
                            id: purchaseDraftListView
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: ShopBridge.allPurchaseDrafts

                            delegate: Rectangle {
                                id: draftDelegate
                                required property var modelData
                                width: purchaseDraftListView.width
                                height: 46
                                radius: 7
                                color: root.cardPowder
                                border.color: root.borderSoft
                                border.width: 1

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 8
                                    anchors.rightMargin: 10
                                    spacing: 8
                                    PhotoSlot {
                                        Layout.preferredWidth: 34
                                        Layout.preferredHeight: 34
                                        imagePath: draftDelegate.modelData.imagePath || ""
                                        itemTitle: draftDelegate.modelData.title
                                        entityKind: "catalog"
                                        entityKey: draftDelegate.modelData.sku
                                        labelSize: 9
                                    }
                                    Label {
                                        text: "[" + draftDelegate.modelData.supplier + "] " + draftDelegate.modelData.title + " ×" + draftDelegate.modelData.quantity
                                        color: root.textPlum
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        text: Number(draftDelegate.modelData.lineTotal).toFixed(2) + " BYN"
                                        color: root.accentPink
                                        font.bold: true
                                    }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            FloralButton { text: "Очистить черновики"; onClicked: ShopBridge.clearAllPurchaseDrafts() }
                            Item { Layout.fillWidth: true }
                            FloralButton { text: "Провести все закупки"; primaryAccent: true; onClicked: ShopBridge.confirmAllPurchases() }
                        }
                    }
                }
            }

            // =================================================================
            // TAB 2: Единая студия «Сборка букета» (интегрированный подбор + состав + визуальный контроль качества + модалка сборки)
            // =================================================================
            Rectangle {
                id: bouquetStudio
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: 12
                color: root.cardBg
                border.color: root.borderSoft
                border.width: 1

                property var qEval: {
                    let _rev = root.bouquetDraftRevision + (assembleCountSpin ? assembleCountSpin.value : 1)
                    return root.computeBouquetQuality(assembleCountSpin ? assembleCountSpin.value : 1)
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 12

                    // Top unified assistant bar: Quick recommendation by favorite flower & budget
                    Rectangle {
                        Layout.fillWidth: true
                        radius: 10
                        color: root.cardLychee
                        border.color: root.borderSoft
                        border.width: 1
                        implicitHeight: recStripCol.implicitHeight + 18

                        ColumnLayout {
                            id: recStripCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 9
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                Label {
                                    text: "Подбор по пожеланию:"
                                    color: root.textPlum
                                    font.pixelSize: 13
                                    font.bold: true
                                }

                                FloralComboBox {
                                    id: favoriteFlowerCombo
                                    Layout.fillWidth: true
                                    Layout.maximumWidth: 340
                                    editable: true
                                    textRole: "title"
                                    placeholderText: "Выберите любимый цветок..."
                                    model: ShopBridge.availableFlowers || []
                                    onItemPicked: function(picked) {
                                        if (picked && picked.sku) {
                                            root.selectedFavoriteSku = picked.sku
                                            editText = picked.title
                                            root.refreshRecommendations()
                                        }
                                    }
                                }

                                Label { text: "Бюджет:"; color: root.textMuted; font.pixelSize: 12 }

                                FloralTextField {
                                    id: prefBudgetInput
                                    Layout.preferredWidth: 96
                                    placeholderText: "BYN"
                                    text: "80"
                                    onTextChanged: root.refreshRecommendations()
                                }

                                FloralButton {
                                    text: "Подобрать"
                                    softAccent: true
                                    onClicked: root.refreshRecommendations()
                                }

                                Item { Layout.fillWidth: true }

                                Label {
                                    visible: root.recommendationStatusMessage.length > 0
                                    text: root.recommendationStatusMessage
                                    color: root.recommendationInsufficientStock ? root.warnText : root.textMuted
                                    font.pixelSize: 12
                                    elide: Text.ElideRight
                                    Layout.maximumWidth: 360
                                }
                            }

                            // Horizontal quick-apply suggestion cards (only visible when options exist)
                            RowLayout {
                                visible: root.bouquetRecommendations.length > 0
                                Layout.fillWidth: true
                                spacing: 10

                                Repeater {
                                    model: root.bouquetRecommendations
                                    delegate: Rectangle {
                                        id: recChip
                                        required property var modelData
                                        Layout.fillWidth: true
                                        implicitHeight: 62
                                        radius: 9
                                        color: root.cardBg
                                        border.color: recChip.modelData.withinBudget ? root.borderRose : root.warnBorder
                                        border.width: 1

                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.margins: 8
                                            spacing: 8

                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 2
                                                Label {
                                                    text: recChip.modelData.title + " • " + Number(recChip.modelData.estimatedPrice).toFixed(2) + " BYN"
                                                    color: root.textPlum
                                                    font.pixelSize: 12
                                                    font.bold: true
                                                    elide: Text.ElideRight
                                                    Layout.fillWidth: true
                                                }
                                                Label {
                                                    text: recChip.modelData.compositionText
                                                    color: root.textMuted
                                                    font.pixelSize: 11
                                                    elide: Text.ElideRight
                                                    Layout.fillWidth: true
                                                }
                                            }

                                            FloralButton {
                                                text: "Применить"
                                                primaryAccent: true
                                                implicitHeight: 28
                                                onClicked: {
                                                    ShopBridge.applyRecommendationToDraft(
                                                        recChip.modelData.components,
                                                        recChip.modelData.title,
                                                        recChip.modelData.style
                                                    )
                                                    root.pendingBouquetTitle = recChip.modelData.title
                                                    root.pendingBouquetStyle = recChip.modelData.style
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Lower unified workspace: Left = Bouquet Composition, Right = Visual Quality Control Checklist
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 14

                        // LEFT: Состав букета
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 10

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Label {
                                    text: "Состав букета"
                                    color: root.textPlum
                                    font.pixelSize: 16
                                    font.bold: true
                                    Layout.fillWidth: true
                                }
                                FloralButton {
                                    text: "Очистить состав"
                                    onClicked: {
                                        ShopBridge.clearBouquetDraft()
                                        root.pendingBouquetTitle = ""
                                        root.pendingBouquetStyle = ""
                                        flowerQtySpin.value = 5
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                FloralComboBox {
                                    id: flowerSelectCombo
                                    Layout.fillWidth: true
                                    model: ShopBridge.availableFlowers
                                    textRole: "title"
                                }
                                FloralSpinBox {
                                    id: flowerQtySpin
                                    from: 1
                                    to: 200
                                    value: 5
                                }
                                FloralButton {
                                    text: "+ Добавить"
                                    primaryAccent: true
                                    onClicked: {
                                        if (flowerSelectCombo.currentIndex >= 0 && flowerSelectCombo.count > 0) {
                                            let fl = ShopBridge.availableFlowers[flowerSelectCombo.currentIndex]
                                            ShopBridge.addBouquetComponent(fl.sku, flowerQtySpin.value)
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                radius: 10
                                color: root.bgMain
                                border.color: root.borderSoft
                                border.width: 1

                                ListView {
                                    id: bouquetDraftView
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    clip: true
                                    spacing: 6
                                    model: {
                                        let _touch = root.bouquetDraftRevision
                                        return ShopBridge.bouquetDraft
                                    }

                                    Label {
                                        anchors.centerIn: parent
                                        visible: bouquetDraftView.count === 0
                                        text: "Выберите цветок выше или примените готовый подбор"
                                        color: root.textMuted
                                        font.pixelSize: 13
                                    }

                                    delegate: Rectangle {
                                        id: bouquetDraftDelegate
                                        required property var modelData
                                        width: bouquetDraftView.width
                                        height: 56
                                        radius: 8
                                        color: root.cardBg
                                        border.color: root.borderSoft
                                        border.width: 1

                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: 8
                                            anchors.rightMargin: 8
                                            spacing: 10

                                            PhotoSlot {
                                                Layout.preferredWidth: 40
                                                Layout.preferredHeight: 40
                                                imagePath: bouquetDraftDelegate.modelData.imagePath || ""
                                                itemTitle: bouquetDraftDelegate.modelData.title
                                                labelSize: 8
                                            }

                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 1
                                                Label {
                                                    text: bouquetDraftDelegate.modelData.title
                                                    color: root.textPlum
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    elide: Text.ElideRight
                                                    Layout.fillWidth: true
                                                }
                                                Label {
                                                    text: Number(bouquetDraftDelegate.modelData.unitPrice).toFixed(2) + " BYN / шт.  •  на складе: " + bouquetDraftDelegate.modelData.stock
                                                    color: root.textMuted
                                                    font.pixelSize: 11
                                                    elide: Text.ElideRight
                                                    Layout.fillWidth: true
                                                }
                                            }

                                            FloralSpinBox {
                                                from: 0
                                                to: 999
                                                value: Number(bouquetDraftDelegate.modelData.quantity)
                                                implicitWidth: 108
                                                implicitHeight: 30
                                                onValueModified: function(nextQ) {
                                                    ShopBridge.setBouquetComponentQuantity(bouquetDraftDelegate.modelData.sku, nextQ)
                                                }
                                            }

                                            Label {
                                                text: (Number(bouquetDraftDelegate.modelData.unitPrice) * Number(bouquetDraftDelegate.modelData.quantity)).toFixed(2) + " BYN"
                                                color: root.accentPink
                                                font.bold: true
                                                font.pixelSize: 13
                                                Layout.preferredWidth: 80
                                                horizontalAlignment: Text.AlignRight
                                            }

                                            Rectangle {
                                                Layout.preferredWidth: 30
                                                Layout.preferredHeight: 30
                                                radius: 6
                                                color: bqTrashMouse.containsMouse ? "#F3D6D8" : root.warnBg
                                                border.color: root.warnBorder
                                                border.width: 1
                                                TrashIcon { anchors.centerIn: parent; iconColor: root.warnText }
                                                MouseArea {
                                                    id: bqTrashMouse
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                    cursorShape: Qt.PointingHandCursor
                                                    onClicked: ShopBridge.removeBouquetComponent(bouquetDraftDelegate.modelData.sku)
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            // Bottom action bar -> opens Assemble Bouquet Modal
                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: 54
                                radius: 10
                                color: root.cardPowder
                                border.color: root.borderSoft
                                border.width: 1

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 14
                                    anchors.rightMargin: 10
                                    spacing: 12

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 1
                                        Label {
                                            text: "Компоненты букета: " + root.calcBouquetComponentsTotal().toFixed(2) + " BYN"
                                            color: root.textPlum
                                            font.pixelSize: 14
                                            font.bold: true
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            text: "Стеблей: " + Number(bouquetStudio.qEval.totalStems || 0) +
                                                  " шт.  •  Название, стиль и работа флориста указываются далее"
                                            color: root.textMuted
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                    }

                                    FloralButton {
                                        text: "Собрать букет →"
                                        primaryAccent: true
                                        implicitHeight: 38
                                        implicitWidth: 165
                                        enabled: !bouquetStudio.qEval.isEmpty
                                        onClicked: assembleBouquetDialog.openForAssembly()
                                    }
                                }
                            }
                        }

                        // RIGHT: Visual 4-tile Quality Control checklist (scannable in 1 second!)
                        Rectangle {
                            id: qualityPane
                            Layout.preferredWidth: 420
                            Layout.fillHeight: true
                            radius: 10
                            color: root.cardLychee
                            border.color: root.borderSoft
                            border.width: 1

                            readonly property var q: bouquetStudio.qEval

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 10

                                // Header + Overall status pill
                                RowLayout {
                                    Layout.fillWidth: true
                                    Label {
                                        text: "Контроль качества"
                                        color: root.textPlum
                                        font.pixelSize: 15
                                        font.bold: true
                                        Layout.fillWidth: true
                                    }
                                    Rectangle {
                                        radius: 12
                                        implicitHeight: 26
                                        implicitWidth: qBadgeLbl.implicitWidth + 18
                                        color: qualityPane.q.isEmpty
                                               ? root.cardBg
                                               : (qualityPane.q.hasWarnings ? root.warnBg : root.okBg)
                                        border.color: qualityPane.q.isEmpty
                                                      ? root.borderSoft
                                                      : (qualityPane.q.hasWarnings ? root.warnBorder : root.okBorder)
                                        border.width: 1
                                        Label {
                                            id: qBadgeLbl
                                            anchors.centerIn: parent
                                            text: qualityPane.q.isEmpty
                                                  ? "Ожидает состав"
                                                  : (qualityPane.q.hasWarnings
                                                     ? ("Замечания (" + qualityPane.q.warningCount + ")")
                                                     : "✓ Готово к сборке")
                                            color: qualityPane.q.isEmpty
                                                   ? root.textMuted
                                                   : (qualityPane.q.hasWarnings ? root.warnText : root.okText)
                                            font.pixelSize: 12
                                            font.bold: true
                                        }
                                    }
                                }

                                // Tile 1: Stem count parity
                                Rectangle {
                                    id: tileStems
                                    Layout.fillWidth: true
                                    radius: 9
                                    implicitHeight: t1Col.implicitHeight + 16
                                    readonly property bool isWarn: !qualityPane.q.isEmpty && qualityPane.q.evenStems
                                    readonly property bool isOk: !qualityPane.q.isEmpty && !qualityPane.q.evenStems && qualityPane.q.totalStems > 0
                                    color: isWarn ? root.warnBg : (isOk ? root.okBg : root.cardBg)
                                    border.color: isWarn ? root.warnBorder : (isOk ? root.okBorder : root.borderSoft)
                                    border.width: 1

                                    ColumnLayout {
                                        id: t1Col
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 8
                                        spacing: 6

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            Rectangle {
                                                width: 24; height: 24; radius: 12
                                                color: tileStems.isWarn ? root.floralRose : (tileStems.isOk ? root.accentPink : root.borderSoft)
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: tileStems.isWarn ? "!" : (tileStems.isOk ? "✓" : "•")
                                                    color: "#FFFFFF"
                                                    font.pixelSize: 12
                                                    font.bold: true
                                                }
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 1
                                                Label {
                                                    text: "Количество стеблей"
                                                    color: root.textPlum
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    Layout.fillWidth: true
                                                }
                                                Label {
                                                    text: qualityPane.q.isEmpty
                                                          ? "Не добавлено ни одного цветка"
                                                          : (qualityPane.q.evenStems
                                                             ? (qualityPane.q.totalStems + " шт. — чётное (лучше нечётное)")
                                                             : (qualityPane.q.totalStems + " шт. — нечётное, всё верно"))
                                                    color: tileStems.isWarn ? root.warnText : root.textMuted
                                                    font.pixelSize: 11
                                                    elide: Text.ElideRight
                                                    Layout.fillWidth: true
                                                }
                                            }
                                        }

                                        RowLayout {
                                            visible: tileStems.isWarn
                                            spacing: 6
                                            FloralButton {
                                                text: "+1 стебель"
                                                softAccent: true
                                                implicitHeight: 26
                                                font.pixelSize: 12
                                                onClicked: {
                                                    let draft = ShopBridge.bouquetDraft || []
                                                    for (let i = 0; i < draft.length; ++i) {
                                                        if (!root.isAccessoryOrCareItem(draft[i])) {
                                                            ShopBridge.addBouquetComponent(draft[i].sku, 1)
                                                            break
                                                        }
                                                    }
                                                }
                                            }
                                            FloralButton {
                                                text: "−1 стебель"
                                                dangerAccent: true
                                                implicitHeight: 26
                                                font.pixelSize: 12
                                                onClicked: {
                                                    let draft = ShopBridge.bouquetDraft || []
                                                    for (let i = 0; i < draft.length; ++i) {
                                                        if (!root.isAccessoryOrCareItem(draft[i]) && Number(draft[i].quantity) > 0) {
                                                            ShopBridge.setBouquetComponentQuantity(draft[i].sku, Number(draft[i].quantity) - 1)
                                                            break
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }

                                // Tile 2: Care & plant compatibility
                                Rectangle {
                                    id: tileCompat
                                    Layout.fillWidth: true
                                    radius: 9
                                    implicitHeight: t2Col.implicitHeight + 16
                                    readonly property bool isWarn: !qualityPane.q.isEmpty && qualityPane.q.hasConflict
                                    readonly property bool isOk: !qualityPane.q.isEmpty && !qualityPane.q.hasConflict
                                    color: isWarn ? root.warnBg : (isOk ? root.okBg : root.cardBg)
                                    border.color: isWarn ? root.warnBorder : (isOk ? root.okBorder : root.borderSoft)
                                    border.width: 1

                                    ColumnLayout {
                                        id: t2Col
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 8
                                        spacing: 6

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            Rectangle {
                                                width: 24; height: 24; radius: 12
                                                color: tileCompat.isWarn ? root.floralRose : (tileCompat.isOk ? root.accentPink : root.borderSoft)
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: tileCompat.isWarn ? "!" : (tileCompat.isOk ? "✓" : "•")
                                                    color: "#FFFFFF"
                                                    font.pixelSize: 12
                                                    font.bold: true
                                                }
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 1
                                                Label {
                                                    text: "Совместимость ухода"
                                                    color: root.textPlum
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    Layout.fillWidth: true
                                                }
                                                Label {
                                                    text: qualityPane.q.isEmpty
                                                          ? "Проверка совместимости растений"
                                                          : (qualityPane.q.hasConflict
                                                             ? "Конфликт: срезка смешана с горшечными/сухоцветами"
                                                             : "Все растения совместимы по уходу")
                                                    color: tileCompat.isWarn ? root.warnText : root.textMuted
                                                    font.pixelSize: 11
                                                    wrapMode: Text.WordWrap
                                                    Layout.fillWidth: true
                                                }
                                            }
                                        }

                                        FloralButton {
                                            visible: tileCompat.isWarn
                                            text: "Убрать несовместимые"
                                            dangerAccent: true
                                            implicitHeight: 26
                                            font.pixelSize: 12
                                            onClicked: {
                                                let draft = ShopBridge.bouquetDraft || []
                                                for (let i = 0; i < draft.length; ++i) {
                                                    if (root.isIncompatibleWithCutFlowers(draft[i])) {
                                                        ShopBridge.removeBouquetComponent(draft[i].sku)
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }

                                // Tile 3: Care sachet & wrapping (soft recommendation)
                                Rectangle {
                                    id: tileCare
                                    Layout.fillWidth: true
                                    radius: 9
                                    implicitHeight: t3Col.implicitHeight + 16
                                    readonly property bool isHint: !qualityPane.q.isEmpty && (qualityPane.q.missingCare || qualityPane.q.missingWrap)
                                    readonly property bool isOk: !qualityPane.q.isEmpty && !isHint
                                    color: isHint ? root.infoBg : (isOk ? root.okBg : root.cardBg)
                                    border.color: isHint ? root.infoBorder : (isOk ? root.okBorder : root.borderSoft)
                                    border.width: 1

                                    ColumnLayout {
                                        id: t3Col
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 8
                                        spacing: 6

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 8
                                            Rectangle {
                                                width: 24; height: 24; radius: 12
                                                color: tileCare.isHint ? "#A6895B" : (tileCare.isOk ? root.accentPink : root.borderSoft)
                                                Label {
                                                    anchors.centerIn: parent
                                                    text: tileCare.isHint ? "i" : (tileCare.isOk ? "✓" : "•")
                                                    color: "#FFFFFF"
                                                    font.pixelSize: 12
                                                    font.bold: true
                                                }
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 1
                                                Label {
                                                    text: "Свежесть и упаковка"
                                                    color: root.textPlum
                                                    font.pixelSize: 13
                                                    font.bold: true
                                                    Layout.fillWidth: true
                                                }
                                                Label {
                                                    text: qualityPane.q.isEmpty
                                                          ? "Подкормка Chrysal и флористическая упаковка"
                                                          : (tileCare.isHint
                                                             ? "Рекомендуется добавить к свежим цветам"
                                                             : "Подкормка и упаковка добавлены")
                                                    color: tileCare.isHint ? root.infoText : root.textMuted
                                                    font.pixelSize: 11
                                                    Layout.fillWidth: true
                                                }
                                            }
                                        }

                                        RowLayout {
                                            visible: tileCare.isHint
                                            spacing: 6
                                            FloralButton {
                                                visible: qualityPane.q.missingCare
                                                text: "+ Chrysal"
                                                softAccent: true
                                                implicitHeight: 26
                                                font.pixelSize: 12
                                                onClicked: root.addQuickAccessoryByKeyword("chrysal")
                                            }
                                            FloralButton {
                                                visible: qualityPane.q.missingWrap
                                                text: "+ Упаковка"
                                                softAccent: true
                                                implicitHeight: 26
                                                font.pixelSize: 12
                                                onClicked: root.addQuickAccessoryByKeyword("крафт")
                                            }
                                        }
                                    }
                                }

                                // Tile 4: Warehouse stock sufficiency
                                Rectangle {
                                    id: tileStock
                                    Layout.fillWidth: true
                                    radius: 9
                                    implicitHeight: t4Row.implicitHeight + 16
                                    readonly property bool isWarn: !qualityPane.q.isEmpty && qualityPane.q.hasStockShortage
                                    readonly property bool isOk: !qualityPane.q.isEmpty && !qualityPane.q.hasStockShortage
                                    color: isWarn ? root.warnBg : (isOk ? root.okBg : root.cardBg)
                                    border.color: isWarn ? root.warnBorder : (isOk ? root.okBorder : root.borderSoft)
                                    border.width: 1

                                    RowLayout {
                                        id: t4Row
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 8
                                        spacing: 8
                                        Rectangle {
                                            width: 24; height: 24; radius: 12
                                            color: tileStock.isWarn ? root.floralRose : (tileStock.isOk ? root.accentPink : root.borderSoft)
                                            Label {
                                                anchors.centerIn: parent
                                                text: tileStock.isWarn ? "!" : (tileStock.isOk ? "✓" : "•")
                                                color: "#FFFFFF"
                                                font.pixelSize: 12
                                                font.bold: true
                                            }
                                        }
                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 1
                                            Label {
                                                text: "Наличие на складе"
                                                color: root.textPlum
                                                font.pixelSize: 13
                                                font.bold: true
                                                Layout.fillWidth: true
                                            }
                                            Label {
                                                text: qualityPane.q.isEmpty
                                                      ? "Автопроверка остатков по компонентам"
                                                      : (qualityPane.q.hasStockShortage
                                                         ? ("Нехватка «" + qualityPane.q.bottleneckTitle + "» (макс. " + qualityPane.q.maxPossibleBouquets + " шт.)" +
                                                            (qualityPane.q.bottleneckSupplierHint ? (" • " + qualityPane.q.bottleneckSupplierHint) : ""))
                                                         : ("Хватает максимум на " + qualityPane.q.maxPossibleBouquets + " букет(ов)"))
                                                color: tileStock.isWarn ? root.warnText : root.textMuted
                                                font.pixelSize: 11
                                                wrapMode: Text.WordWrap
                                                Layout.fillWidth: true
                                            }
                                        }
                                    }
                                }

                                Item { Layout.fillHeight: true }
                            }
                        }
                    }
                }
            }

            // =================================================================
            // TAB 3: Заказы (просмотр, QR-квитанция, выполнение, отмена с возвратом остатков, удаление)
            // =================================================================
            ColumnLayout {
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Label {
                        text: "Заказы клиентов"
                        color: root.textPlum
                        font.pixelSize: 18
                        font.bold: true
                    }

                    Label {
                        Layout.fillWidth: true
                        text: {
                            let all = ShopBridge ? (ShopBridge.ordersList || []) : []
                            let active = 0
                            let revenue = 0.0
                            for (let i = 0; i < all.length; ++i) {
                                if (!all[i].cancelled) {
                                    revenue += Number(all[i].total || 0)
                                    if (!all[i].completed) active += 1
                                }
                            }
                            return "Всего: " + all.length + "  •  В работе: " + active + "  •  Выручка: " + revenue.toFixed(2) + " BYN"
                        }
                        color: root.textMuted
                        font.pixelSize: 13
                    }

                    FloralComboBox {
                        id: orderStatusFilterCombo
                        Layout.preferredWidth: 190
                        model: ["Все заказы", "Активные", "Выполненные", "Отменённые"]
                        onCurrentIndexChanged: root.orderStatusFilter = currentIndex
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 12
                    color: root.cardBg
                    border.color: root.borderSoft
                    border.width: 1

                    ListView {
                        id: ordersListView
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10
                        clip: true

                        model: {
                            let raw = ShopBridge ? (ShopBridge.ordersList || []) : []
                            let res = []
                            for (let i = raw.length - 1; i >= 0; --i) {
                                let ord = raw[i]
                                if (root.orderStatusFilter === 1 && (ord.cancelled || ord.completed)) continue
                                if (root.orderStatusFilter === 2 && !ord.completed) continue
                                if (root.orderStatusFilter === 3 && !ord.cancelled) continue
                                res.push(ord)
                            }
                            return res
                        }

                        Label {
                            anchors.centerIn: parent
                            visible: ordersListView.count === 0
                            text: "Заказов по выбранному фильтру пока нет"
                            color: root.textMuted
                            font.pixelSize: 14
                        }

                        delegate: Rectangle {
                            id: orderRow
                            required property var modelData
                            width: ordersListView.width
                            height: 98
                            radius: 10
                            color: orderRow.modelData.cancelled ? root.warnBg : root.accentSoftBg
                            border.color: orderRow.modelData.cancelled ? root.warnBorder : root.borderSoft
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 10

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 8
                                        Label {
                                            text: "Заказ №" + orderRow.modelData.orderId + " — " + orderRow.modelData.client
                                            color: root.textPlum
                                            font.pixelSize: 14
                                            font.bold: true
                                            elide: Text.ElideRight
                                        }
                                        Rectangle {
                                            radius: 6
                                            implicitHeight: 22
                                            implicitWidth: statusPillLbl.implicitWidth + 14
                                            color: orderRow.modelData.cancelled
                                                   ? "#F3D6D8"
                                                   : (orderRow.modelData.completed ? root.okBg : root.cardPowder)
                                            border.color: orderRow.modelData.cancelled
                                                          ? root.warnBorder
                                                          : (orderRow.modelData.completed ? root.okBorder : root.borderRose)
                                            border.width: 1
                                            Label {
                                                id: statusPillLbl
                                                anchors.centerIn: parent
                                                text: orderRow.modelData.statusText || "Новый"
                                                color: orderRow.modelData.cancelled
                                                       ? root.warnText
                                                       : (orderRow.modelData.completed ? root.okText : root.textPlum)
                                                font.pixelSize: 11
                                                font.bold: true
                                            }
                                        }
                                        Item { Layout.fillWidth: true }
                                    }

                                    Label {
                                        text: "Тел.: " + orderRow.modelData.phone +
                                              "  •  " + orderRow.modelData.executionDate + " " + orderRow.modelData.deliveryTime +
                                              "  •  " + orderRow.modelData.methodText
                                        color: root.textMuted
                                        font.pixelSize: 12
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }

                                    Label {
                                        text: "Состав: " + orderRow.modelData.itemsSummary +
                                              "  •  Флорист: " + (orderRow.modelData.employee || "—")
                                        color: root.textPlum
                                        font.pixelSize: 12
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }

                                Label {
                                    text: Number(orderRow.modelData.total).toFixed(2) + " BYN"
                                    color: root.accentPink
                                    font.pixelSize: 16
                                    font.bold: true
                                }

                                FloralButton {
                                    text: "QR-чек"
                                    softAccent: true
                                    onClicked: qrLabelDialog.openForOrder(orderRow.modelData.orderId)
                                }

                                FloralButton {
                                    text: "Выполнен"
                                    primaryAccent: true
                                    visible: !orderRow.modelData.cancelled && !orderRow.modelData.completed
                                    onClicked: {
                                        if (ShopBridge !== null) ShopBridge.completeOrder(orderRow.modelData.orderId)
                                    }
                                }

                                FloralButton {
                                    text: "Отменить"
                                    visible: !orderRow.modelData.cancelled && !orderRow.modelData.completed
                                    onClicked: {
                                        if (ShopBridge !== null) ShopBridge.cancelOrder(orderRow.modelData.orderId)
                                    }
                                }

                                FloralButton {
                                    text: "Удалить"
                                    dangerAccent: true
                                    visible: ShopBridge !== null && ShopBridge.isAdmin
                                    onClicked: {
                                        if (ShopBridge !== null) ShopBridge.deleteOrder(orderRow.modelData.orderId)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // =================================================================
            // TAB 4: Сотрудники (Admin only, password-based accounts, aligned right buttons)
            // =================================================================
            ColumnLayout {
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Label {
                        text: "Сотрудники"
                        color: root.textPlum
                        font.pixelSize: 18
                        font.bold: true
                        Layout.fillWidth: true
                    }

                    Label {
                        text: ShopBridge !== null && ShopBridge.currentEmployeeName.length > 0
                              ? "Текущий пользователь: " + ShopBridge.currentEmployeeName
                              : ""
                        color: root.textMuted
                        font.pixelSize: 13
                    }

                    FloralButton {
                        text: "+ Добавить сотрудника"
                        primaryAccent: true
                        visible: ShopBridge !== null && ShopBridge.isAdmin
                        onClicked: employeeDialog.openForAdd()
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 12
                    color: root.cardBg
                    border.color: root.borderSoft
                    border.width: 1

                    ListView {
                        id: employeesListView
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10
                        clip: true
                        model: root.employeesList

                        delegate: Rectangle {
                            id: empRow
                            required property var modelData
                            required property int index
                            width: employeesListView.width
                            height: 82
                            radius: 10
                            color: root.accentSoftBg
                            border.color: root.borderSoft
                            border.width: 1

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 3

                                    Label {
                                        text: empRow.modelData.fullName + "  [" + empRow.modelData.roleName + "]"
                                        color: root.textPlum
                                        font.pixelSize: 14
                                        font.bold: true
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }

                                    Label {
                                        text: "Должность: " + empRow.modelData.position +
                                              "  •  Смена: " + empRow.modelData.shift +
                                              "  •  Логин: " + empRow.modelData.login
                                        color: root.textMuted
                                        font.pixelSize: 12
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }

                                    Label {
                                        text: "Телефон: " + empRow.modelData.phone
                                        color: root.textMuted
                                        font.pixelSize: 12
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                }

                                FloralButton {
                                    text: "Изменить"
                                    onClicked: employeeDialog.openForEdit(empRow.modelData)
                                }

                                FloralButton {
                                    text: "Удалить"
                                    dangerAccent: true
                                    onClicked: {
                                        if (ShopBridge !== null) ShopBridge.removeEmployee(empRow.modelData.login)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
