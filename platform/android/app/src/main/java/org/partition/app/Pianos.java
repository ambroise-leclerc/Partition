package org.partition.app;

import android.content.Context;
import android.media.midi.MidiDevice;
import android.media.midi.MidiDeviceInfo;
import android.media.midi.MidiInputPort;
import android.media.midi.MidiManager;
import android.media.midi.MidiOutputPort;
import android.media.midi.MidiReceiver;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;

import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;
import java.util.concurrent.ConcurrentHashMap;

/** The pianos plugged into the telephone or the tablet: all are opened, and their notes go to the native library (MidiAndroid.cpp). */
final class Pianos {
    private static final int PORTS = 16;    // a number for each port: device * PORTS + port
    private static final Map<Integer, MidiInputPort> outputs = new ConcurrentHashMap<>();    // what the piano plays, Android calls it an input
    // The two below belong to the main thread.
    private static final Map<Integer, MidiDevice> devices = new TreeMap<>();
    private static final List<MidiOutputPort> listened = new ArrayList<>();
    private static boolean started;

    private Pianos() { }

    private static native void begin();
    private static native void changed(int[] inputs, String[] inputNames, int[] outputs, String[] outputNames);
    private static native void received(int input, byte[] bytes, int offset, int count);

    @SuppressWarnings("deprecation")    // the lists by transport need Android 13
    static void start(Context context) {
        if (started) return;
        started = true;
        begin();
        final MidiManager manager = context.getSystemService(MidiManager.class);
        if (manager == null) return;        // no MIDI on this device
        final Handler main = new Handler(Looper.getMainLooper());
        manager.registerDeviceCallback(new MidiManager.DeviceCallback() {
            @Override public void onDeviceAdded(MidiDeviceInfo device) { open(manager, device, main); }
            @Override public void onDeviceRemoved(MidiDeviceInfo device) { close(device.getId()); }
        }, main);
        for (MidiDeviceInfo device : manager.getDevices()) open(manager, device, main);
    }

    private static void open(MidiManager manager, MidiDeviceInfo info, Handler main) {
        manager.openDevice(info, device -> {
            if (device == null) return;
            final int id = info.getId();
            if (devices.containsKey(id)) {      // announced twice: in the list and by the callback
                quietly(device);
                return;
            }
            devices.put(id, device);
            for (int port = 0; port < Math.min(PORTS, info.getOutputPortCount()); ++port) {
                final MidiOutputPort heard = device.openOutputPort(port);
                if (heard == null) continue;
                final int number = id * PORTS + port;
                heard.connect(new MidiReceiver() {
                    @Override public void onSend(byte[] bytes, int offset, int count, long timestamp) { received(number, bytes, offset, count); }
                });
                listened.add(heard);
            }
            for (int port = 0; port < Math.min(PORTS, info.getInputPortCount()); ++port) {
                final MidiInputPort played = device.openInputPort(port);
                if (played != null) outputs.put(id * PORTS + port, played);
            }
            tell();
        }, main);
    }

    private static void close(int id) {
        final MidiDevice device = devices.remove(id);
        if (device == null) return;
        outputs.keySet().removeIf(number -> number / PORTS == id);
        quietly(device);
        tell();
    }

    private static void quietly(MidiDevice device) {
        try {
            device.close();
        } catch (IOException ignored) {
            // it was unplugged
        }
    }

    private static void tell() {
        final List<Integer> in = new ArrayList<>(), out = new ArrayList<>();
        final List<String> inNames = new ArrayList<>(), outNames = new ArrayList<>();
        for (Map.Entry<Integer, MidiDevice> entry : devices.entrySet()) {
            final MidiDeviceInfo info = entry.getValue().getInfo();
            final Bundle properties = info.getProperties();
            final String product = properties.getString(MidiDeviceInfo.PROPERTY_PRODUCT), full = properties.getString(MidiDeviceInfo.PROPERTY_NAME);
            final String name = product != null ? product : full != null ? full : "Piano";
            for (int port = 0; port < Math.min(PORTS, info.getOutputPortCount()); ++port) {
                in.add(entry.getKey() * PORTS + port);
                inNames.add(name);
            }
            for (int port = 0; port < Math.min(PORTS, info.getInputPortCount()); ++port) {
                if (!outputs.containsKey(entry.getKey() * PORTS + port)) continue;      // another application holds it
                out.add(entry.getKey() * PORTS + port);
                outNames.add(name);
            }
        }
        changed(in.stream().mapToInt(Integer::intValue).toArray(), inNames.toArray(new String[0]), out.stream().mapToInt(Integer::intValue).toArray(), outNames.toArray(new String[0]));
    }

    /** Called by the native library, from its own threads. */
    static void send(int output, int status, int data1, int data2) {
        final MidiInputPort port = outputs.get(output);
        if (port == null) return;
        final int kind = status & 0xF0;
        final byte[] message = {(byte) status, (byte) data1, (byte) data2};
        try {
            port.send(message, 0, kind == 0xC0 || kind == 0xD0 ? 2 : 3);
        } catch (IOException ignored) {
            // it was unplugged: onDeviceRemoved comes next
        }
    }
}
