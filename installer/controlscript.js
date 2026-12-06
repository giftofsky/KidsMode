// IFW's own first page is one bare sentence. A control script runs before the pages are shown and
// its <Page>Callback fires each time one is entered, so this is where that page gets its text -
// a component script is too late for it. The bear in the corner comes from <Logo> in config.xml.
function Controller() { }

Controller.prototype.IntroductionPageCallback = function () {
    var page = gui.currentPageWidget();
    if (page !== null) {
        // The setup file is always named KidsMode-Setup.exe, so a parent holding two of them cannot
        // tell which version either one carries - the number has to be inside the wizard.
        // ProductVersion is config.xml's <Version>, which build-installer.ps1 stamps from the exe.
        var version = installer.value("ProductVersion");
        page.title = "Welcome";
        page.MessageLabel.setText(
            "<p><font size=\"5\"><b>A full-screen launcher with a daily time limit.</b></font></p>"
            + "<p><font size=\"2\">Kids Mode " + version + "</font></p>"
            + "<p>The child sees one screen: the apps you approve, one at a time. Today's minutes "
            + "count down only while Kids Mode or one of those apps is on screen. When they run out "
            + "the app is hidden and a PIN pad appears - a grown-up can then add 15 minutes, open "
            + "settings, or quit.</p>"
            + "<p>You set the PIN, the daily limit and the app list the first time Kids Mode starts. "
            + "Install this while logged in as the child's Windows account; it covers the main "
            + "display only.</p>"
            + "<p><i>Kids Mode is a boundary, not a lock: Task Manager, another account or a reboot "
            + "can get around it.</i></p>");
    }
};
