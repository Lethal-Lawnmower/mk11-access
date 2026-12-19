#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Stands in for Orca on a private D-Bus session and prints what it is asked to say.
Used by run_speech_test.sh; never run it on your own session."""
import dbus, dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib

DBusGMainLoop(set_as_default=True)
NAME, PATH = 'org.gnome.Orca1.Service', '/org/gnome/Orca1/Service'
MANAGER = 'org.gnome.Orca1.SpeechManager'

class Service(dbus.service.Object):
    @dbus.service.method(NAME, in_signature='s', out_signature='b')
    def PresentMessage(self, text):
        print('heard:', text, flush=True)
        return True

class Manager(dbus.service.Object):
    @dbus.service.method('org.freedesktop.DBus.Properties', in_signature='ss', out_signature='v')
    def Get(self, interface, name):
        return dbus.Double(50.0)
    @dbus.service.method(MANAGER, in_signature='b', out_signature='b')
    def InterruptSpeech(self, notify):
        print("interrupted", flush=True)
        return True

name = dbus.service.BusName(NAME, dbus.SessionBus())
service, manager = Service(name, PATH), Manager(name, PATH + '/SpeechManager')
print('ready', flush=True)
GLib.MainLoop().run()
