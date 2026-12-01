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
    component.loaded.connect(this, Component.prototype.addShortcutPage);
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

    component.addOperation("CreateShortcut", "@TargetDir@/KidsMode.exe",
        "@StartMenuDir@/Kids Mode.lnk",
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
