"""Host-only ConnMan fixture on a private D-Bus daemon, never the system bus."""
import sys
import dbus,dbus.service,dbus.mainloop.glib
from gi.repository import GLib

dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
bus=dbus.bus.BusConnection(sys.argv[1])
name=dbus.service.BusName('net.connman',bus)
state={'powered':True,'connected':False,'remembered':False,'agent':None}
path='/net/connman/service/wifi_fixture_managed_psk'
def service_properties():
    return {'Type':'wifi','Name':'RetroRun Test & Wi-Fi','State':'online' if state['connected'] else 'idle',
        'Strength':dbus.Byte(73),'Security':dbus.Array(['psk'],signature='s'),'Favorite':dbus.Boolean(state['remembered'])}
class Manager(dbus.service.Object):
    @dbus.service.method('net.connman.Manager',out_signature='a(oa{sv})')
    def GetTechnologies(self):return [('/net/connman/technology/wifi',{'Type':'wifi','Powered':dbus.Boolean(state['powered'])})]
    @dbus.service.method('net.connman.Manager',out_signature='a(oa{sv})')
    def GetServices(self):return [(path,service_properties())]
    @dbus.service.method('net.connman.Manager',in_signature='o',sender_keyword='sender')
    def RegisterAgent(self,path,sender=None):state['agent']=(sender,path)
class Technology(dbus.service.Object):
    @dbus.service.method('net.connman.Technology',in_signature='sv')
    def SetProperty(self,key,value):
        assert key=='Powered';state['powered']=bool(value)
    @dbus.service.method('net.connman.Technology')
    def Scan(self):
        if not state['powered']:raise dbus.DBusException('Technology off',name='net.connman.Error.NotPowered')
class Service(dbus.service.Object):
    @dbus.service.method('net.connman.Service',async_callbacks=('ok','error'))
    def Connect(self,ok,error):
        if state['remembered']:
            state['connected']=True;ok();return
        if not state['agent']:error(dbus.DBusException('Agent missing'));return
        sender,agent=state['agent']
        proxy=dbus.Interface(bus.get_object(sender,agent,introspect=False),'net.connman.Agent')
        def accepted(values):
            if values.get('Passphrase')=='synthetic-secret':
                state['connected']=state['remembered']=True;ok()
            elif values.get('Passphrase')=='reported-only':
                # Authentication failure can arrive before the Connect reply.
                proxy.ReportError(dbus.ObjectPath(path),'invalid-key',reply_handler=lambda:None,error_handler=lambda e:None)
            else:error(dbus.DBusException('Invalid key',name='net.connman.Error.InvalidKey'))
        proxy.RequestInput(dbus.ObjectPath(path),{'Passphrase':{'Type':'psk','Requirement':'mandatory'}},reply_handler=accepted,error_handler=error)
    @dbus.service.method('net.connman.Service')
    def Disconnect(self):state['connected']=False
objects=[Manager(bus,'/'),Technology(bus,'/net/connman/technology/wifi'),Service(bus,path)]
print('READY',flush=True)
GLib.MainLoop().run()
