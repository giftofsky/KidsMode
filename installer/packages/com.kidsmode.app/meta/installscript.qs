function Component()
{
    // Only the installer has a wizard to ask with; the maintenance tool just adds or removes.
    if (!installer.isInstaller())
        return;
    // The defaults, in case the page never gets a chance to speak (a non-interactive install):
    // a desktop icon, and no autostart.
    installer.setValue("KidsMode.DesktopShortcut", "true");
    installer.setValue("KidsMode.StartupShortcut", "false");
    // The Start Menu folder comes from config.xml; the page that picks it offers a list of the
    // machine's existing system folders, which is not a choice a parent can make sense of. The
    // component page is a single pre-checked row for a one-component product: a wasted click.
    installer.setDefaultPageVisible(QInstaller.StartMenuSelection, false);
    installer.setDefaultPageVisible(QInstaller.ComponentSelection, false);
    // Our own folder page is added next to IFW's, which stays in the wizard unless it is hidden
    // here: two pages asking for the same path, in an order that is not stable between runs. This
    // is also the page that refuses a folder holding an installation.
    installer.setDefaultPageVisible(QInstaller.TargetDirectory, false);
    component.loaded.connect(this, Component.prototype.addPages);
}

// Both of our pages, in the order the wizard walks them.
Component.prototype.addPages = function()
{
    this.addTargetPage();
    this.addShortcutPage();
}

// IFW's own page refuses a folder that already holds an installation, and that is the one thing a
// parent updating by hand has to be able to do: the versions before the in-app updater have no other
// way up. This page takes its place and warns about what it finds instead of blocking it.
Component.prototype.addTargetPage = function()
{
    if (!installer.addWizardPage(component, "TargetWidget", QInstaller.TargetDirectory))
        return;
    var page = gui.pageWidgetByObjectName("DynamicTargetWidget");
    if (page === null)
        return;
    page.windowTitle = "Installation Folder";
    page.note.text = "Where Kids Mode goes. Installing a new version here replaces the old one.";
    var self = this;
    page.targetDirectory.text = installer.value("TargetDir").replace(/\//g, "\\");
    page.targetDirectory.textChanged.connect(self, Component.prototype.targetChanged);
    page.targetChooser.clicked.connect(self, Component.prototype.chooseTarget);
    self.targetChanged(page.targetDirectory.text);
}

Component.prototype.chooseTarget = function()
{
    var page = gui.pageWidgetByObjectName("DynamicTargetWidget");
    if (page === null)
        return;
    var dir = QFileDialog.getExistingDirectory("Choose the folder to install Kids Mode into.",
        page.targetDirectory.text);
    if (dir !== "")
        page.targetDirectory.text = dir.replace(/\//g, "\\");
}

// Nothing here deletes or creates anything: the install itself overwrites the old files, so pressing
// Cancel later always leaves the version that is already there in place.
Component.prototype.targetChanged = function(text)
{
    var page = gui.pageWidgetByObjectName("DynamicTargetWidget");
    if (page === null)
        return;
    var dir = String(text).replace(/^\s+|\s+$/g, "").replace(/^"|"$/g, "");
    page.complete = false;
    if (dir === "")
    {
        page.warning.text = "Type a folder, or press Browse...";
        return;
    }
    installer.setValue("TargetDir", dir);
    page.complete = true;
    if (installer.fileExists(dir + "/maintenancetool.exe"))
    {
        // Naming the version here is the answer to "is this file newer than what I have?".
        page.warning.text = "<span style=\"color:#2e8f49;\">Kids Mode "
            + installer.value("ProductVersion") + " will replace the version already in this folder. "
            + "The PIN, the daily limit and the app list live in your user profile, so they are kept.</span>";
    }
    else
    {
        page.warning.text = "";
    }
}

Component.prototype.addShortcutPage = function()
{
    if (!installer.addWizardPage(component, "ShortcutsWidget", QInstaller.ComponentSelection))
        return;
    // IFW names the widget from ShortcutsWidget.ui "Dynamic" + the page name.
    var page = gui.pageWidgetByObjectName("DynamicShortcutsWidget");
    if (page === null)
        return;
    page.windowTitle = "Shortcuts";
    var self = this;
    page.desktopCheck.toggled.connect(self, Component.prototype.desktopToggled);
    page.startupCheck.toggled.connect(self, Component.prototype.startupToggled);
    self.desktopToggled(page.desktopCheck.checked);
    self.startupToggled(page.startupCheck.checked);
}

Component.prototype.desktopToggled = function(checked)
{
    installer.setValue("KidsMode.DesktopShortcut", checked ? "true" : "false");
}

// This one box decides whether the child lands on Kids Mode or on the plain Windows desktop
// after a reboot, so it stays spelled out in red until it is ticked. The colours are mid-tones on
// purpose: the wizard follows the Windows light/dark setting, and these stay readable on both.
Component.prototype.startupToggled = function(checked)
{
    installer.setValue("KidsMode.StartupShortcut", checked ? "true" : "false");
    var page = gui.pageWidgetByObjectName("DynamicShortcutsWidget");
    if (page !== null)
    {
        page.startupNote.text = checked
            ? "<span style=\"color:#2e8f49;\">Good: after a reboot or sign-out this user gets Kids "
              + "Mode straight away.</span>"
            : "<span style=\"color:#d94a45;\"><b>Off means Kids Mode does not start on its own.</b> "
              + "After a reboot or sign-out someone has to open it by hand, and until then the child "
              + "sees the normal Windows desktop. On the child's own PC, turn this on.</span>";
    }
}

Component.prototype.createOperations = function()
{
    component.createOperations();
    var desktop = installer.value("KidsMode.DesktopShortcut") === "true";
    var startup = installer.value("KidsMode.StartupShortcut") === "true";

    // @StartMenuDir@ is only turned into a real path by IFW's Start Menu page, which this installer
    // hides - in a GUI run it stays the bare folder name and the shortcut lands in the setup's
    // current directory. Spell the per-user path out, like the Startup shortcut below.
    component.addOperation("CreateShortcut", "@TargetDir@/KidsMode.exe",
        "@HomeDir@\\AppData\\Roaming\\Microsoft\\Windows\\Start Menu\\Programs\\Kids Mode\\Kids Mode.lnk",
        "workingDirectory=@TargetDir@");

    // The .lnk shows the app icon: resources/app.rc embeds it into the exe.
    if (desktop)
    {
        // @DesktopDir@ is the real desktop folder, so this still works when OneDrive redirects it.
        component.addOperation("CreateShortcut", "@TargetDir@/KidsMode.exe",
            "@DesktopDir@/Kids Mode.lnk",
            "workingDirectory=@TargetDir@");
    }
    if (startup)
    {
        // The one that makes Kids Mode the first thing the child sees after a reboot.
        component.addOperation("CreateShortcut", "@TargetDir@/KidsMode.exe",
            "@HomeDir@\\AppData\\Roaming\\Microsoft\\Windows\\Start Menu\\Programs\\Startup\\Kids Mode.lnk",
            "workingDirectory=@TargetDir@");
    }
}
