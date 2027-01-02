/*
 * Copyright (c) 1995, 2024, Oracle and/or its affiliates. All rights reserved.
 * DO NOT ALTER OR REMOVE COPYRIGHT NOTICES OR THIS FILE HEADER.
 *
 * This code is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 only, as
 * published by the Free Software Foundation.  Oracle designates this
 * particular file as subject to the "Classpath" exception as provided
 * by Oracle in the LICENSE file that accompanied this code.
 *
 * This code is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * version 2 for more details (a copy is included in the LICENSE file that
 * accompanied this code).
 *
 * You should have received a copy of the GNU General Public License version
 * 2 along with this work; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA.
 *
 * Please contact Oracle, 500 Oracle Parkway, Redwood Shores, CA 94065 USA
 * or visit www.oracle.com if you need additional information or have any
 * questions.
 *
 * Modified for Tessel's Orbis OpenJDK runtime (2027): resolve a concrete
 * IPv4 multicast interface and delegate join/leave with it so Orbis
 * sun.nio.ch.Net.getInterface4/IP_MULTICAST_IF (ENOPROTOOPT) is not queried
 * during Minecraft LAN discovery. This modified file remains under the
 * OpenJDK license above (GPL-2.0-only WITH Classpath-exception-2.0).
 * SPDX-License-Identifier: GPL-2.0-only WITH Classpath-exception-2.0
 */
package java.net;

import java.io.IOException;
import java.util.Enumeration;
import java.util.Map;
import java.util.Objects;
import java.util.concurrent.ConcurrentHashMap;

public class MulticastSocket extends DatagramSocket {
    private final Map<InetAddress, NetworkInterface> joinedGroups =
            new ConcurrentHashMap<>();

    final MulticastSocket delegate() {
        return (MulticastSocket) super.delegate();
    }

    MulticastSocket(MulticastSocket delegate) {
        super(delegate);
    }

    public MulticastSocket() throws IOException {
        this(new InetSocketAddress(0));
    }

    public MulticastSocket(int port) throws IOException {
        this(new InetSocketAddress(port));
    }

    public MulticastSocket(SocketAddress bindaddr) throws IOException {
        this(createDelegate(bindaddr, MulticastSocket.class));
    }

    public void setTTL(byte ttl) throws IOException {
        delegate().setTTL(ttl);
    }

    public void setTimeToLive(int ttl) throws IOException {
        delegate().setTimeToLive(ttl);
    }

    public byte getTTL() throws IOException {
        return delegate().getTTL();
    }

    public int getTimeToLive() throws IOException {
        return delegate().getTimeToLive();
    }

    private static InetAddress groupAddress(SocketAddress addr) {
        if (addr instanceof InetSocketAddress) {
            InetAddress a = ((InetSocketAddress) addr).getAddress();
            if (a != null && a.isMulticastAddress()) return a;
        }
        return null;
    }

    private void callJoin(SocketAddress addr, NetworkInterface netIf)
            throws IOException {
        delegate().joinGroup(addr, netIf);
    }

    private void callLeave(SocketAddress addr, NetworkInterface netIf)
            throws IOException {
        delegate().leaveGroup(addr, netIf);
    }

    public void joinGroup(InetAddress mcastaddr) throws IOException {
        Objects.requireNonNull(mcastaddr);
        InetSocketAddress addr = new InetSocketAddress(mcastaddr, 0);
        NetworkInterface netIf = resolveNetworkInterface();
        try {
            callJoin(addr, netIf);
        } catch (IllegalArgumentException e) {
            throw new SocketException("joinGroup failed", e);
        }
        joinedGroups.put(mcastaddr, netIf);
    }

    public void leaveGroup(InetAddress mcastaddr) throws IOException {
        Objects.requireNonNull(mcastaddr);
        InetSocketAddress addr = new InetSocketAddress(mcastaddr, 0);
        NetworkInterface netIf = joinedGroups.get(mcastaddr);
        if (netIf == null) netIf = resolveNetworkInterface();
        try {
            callLeave(addr, netIf);
        } catch (IllegalArgumentException e) {
            throw new SocketException("leaveGroup failed", e);
        }
        joinedGroups.remove(mcastaddr);
    }

    @Override
    public void joinGroup(SocketAddress mcastaddr, NetworkInterface netIf)
            throws IOException {
        InetAddress group = groupAddress(mcastaddr);
        NetworkInterface useIf = netIf;
        if (useIf == null) {
            if (group != null) useIf = joinedGroups.get(group);
            if (useIf == null) useIf = resolveNetworkInterface();
        }
        callJoin(mcastaddr, useIf);
        if (group != null) joinedGroups.put(group, useIf);
    }

    @Override
    public void leaveGroup(SocketAddress mcastaddr, NetworkInterface netIf)
            throws IOException {
        InetAddress group = groupAddress(mcastaddr);
        NetworkInterface useIf = netIf;
        if (useIf == null) {
            if (group != null) useIf = joinedGroups.get(group);
            if (useIf == null) useIf = resolveNetworkInterface();
        }
        callLeave(mcastaddr, useIf);
        if (group != null) joinedGroups.remove(group);
    }

    public void setInterface(InetAddress inf) throws SocketException {
        delegate().setInterface(inf);
    }

    public InetAddress getInterface() throws SocketException {
        return delegate().getInterface();
    }

    public void setNetworkInterface(NetworkInterface netIf)
            throws SocketException {
        delegate().setNetworkInterface(netIf);
    }

    public NetworkInterface getNetworkInterface() throws SocketException {
        try {
            NetworkInterface netIf = delegate().getNetworkInterface();
            if (netIf != null) return netIf;
        } catch (Throwable ignored) {
            // Orbis sun.nio.ch.Net.getInterface4 throws ENOPROTOOPT; fall
            // through to a concrete IPv4 wildcard-capable interface.
        }
        return resolveNetworkInterface();
    }

    public void setLoopbackMode(boolean disable) throws SocketException {
        delegate().setLoopbackMode(disable);
    }

    public boolean getLoopbackMode() throws SocketException {
        return delegate().getLoopbackMode();
    }

    public void send(DatagramPacket p, byte ttl) throws IOException {
        delegate().send(p, ttl);
    }

    private static boolean hasIpv4(NetworkInterface netIf) {
        if (netIf == null) return false;
        try {
            Enumeration<InetAddress> addrs = netIf.getInetAddresses();
            while (addrs != null && addrs.hasMoreElements()) {
                try {
                    InetAddress a = addrs.nextElement();
                    if (a instanceof Inet4Address) return true;
                } catch (Throwable ignored) {
                }
            }
        } catch (Throwable ignored) {
        }
        return false;
    }

    private static boolean isUsableMulticastInterface(NetworkInterface netIf) {
        if (netIf == null) return false;
        try {
            if (!netIf.isUp()) return false;
        } catch (Throwable ignored) {
            return false;
        }
        try {
            if (netIf.isLoopback()) return false;
        } catch (Throwable ignored) {
            return false;
        }
        try {
            if (netIf.isPointToPoint()) return false;
        } catch (Throwable ignored) {
            return false;
        }
        try {
            if (!netIf.supportsMulticast()) return false;
        } catch (Throwable ignored) {
            return false;
        }
        return hasIpv4(netIf);
    }

    private static NetworkInterface syntheticWildcardInterface() {
        InetAddress any;
        try {
            any = InetAddress.getByAddress(new byte[] {0, 0, 0, 0});
        } catch (UnknownHostException e) {
            throw new InternalError(e);
        }
        return new NetworkInterface("0.0.0.0", 0,
                new InetAddress[] {any});
    }

    private static NetworkInterface resolveNetworkInterface() {
        try {
            NetworkInterface def = NetworkInterface.getDefault();
            if (def != null && hasIpv4(def)) return def;
        } catch (Throwable ignored) {
        }
        try {
            Enumeration<NetworkInterface> all =
                    NetworkInterface.getNetworkInterfaces();
            while (all != null && all.hasMoreElements()) {
                try {
                    NetworkInterface netIf = all.nextElement();
                    if (isUsableMulticastInterface(netIf)) return netIf;
                } catch (Throwable ignored) {
                }
            }
        } catch (Throwable ignored) {
        }
        return syntheticWildcardInterface();
    }
}
