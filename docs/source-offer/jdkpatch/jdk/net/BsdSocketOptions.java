package jdk.net;

/*
 * Tessel jdk.net.BsdSocketOptions compatibility patch.
 * Provides the platform socket-options subclass expected by the patched
 * jdk.net module on the Orbis OpenJDK 25 runtime.
 * SPDX-License-Identifier: GPL-3.0-only
 */

public class BsdSocketOptions extends ExtendedSocketOptions.PlatformSocketOptions {
    public BsdSocketOptions() {
    }
}
