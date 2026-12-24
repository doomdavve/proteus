// The browser's connection to a room: WebRTC data channels to a boat_server started with --rtc-port,
// arranged over a WebSocket. wake_velocity_rooms_web.c calls Module.room in place of ENet.
'use strict';
Module.room = (() => {
  const CONNECT = 1, DISCONNECT = 2, MESSAGE = 3; // BoatNetEventKind
  const MOST_EVENTS = 256, MOST_BYTES = 1100, MOST_BUFFERED = 65536;
  const reliable = channel => channel === 0 || channel === 4; // BOAT_NET_CONTROL, BOAT_NET_BOOTSTRAP
  let link = null, events = [], wake = () => {};

  // A connection's callbacks do nothing once it is no longer the current one.
  function release(old) {
    clearTimeout(old.timer);
    old.socket?.close();
    old.peer?.close();
  }

  // Ends the connection: joining reports REASON; later the game reads what has arrived, then the end.
  function fail(current, reason) {
    if (link !== current) return;
    link = null;
    release(current);
    if (!current.open) return current.settle(reason);
    console.log(`Room connection lost: ${reason}`);
    events.push({kind: DISCONNECT});
    wake();
  }

  function receive(current, channel, data) {
    if (link !== current) return;
    if (!(data instanceof ArrayBuffer) || !data.byteLength || data.byteLength > MOST_BYTES)
      return fail(current, 'an invalid message arrived');
    if (events.length >= MOST_EVENTS) {
      // A tab that stood still drops its oldest updates, which newer ones replace, never the messages
      // that must arrive.
      const oldest = events.findIndex(event => event.kind === MESSAGE && !reliable(event.channel));
      if (oldest < 0) return reliable(channel) && fail(current, 'too many messages are waiting');
      events.splice(oldest, 1);
    }
    events.push({kind: MESSAGE, channel, data: new Uint8Array(data)});
    wake();
  }

  function start(current, url) {
    // A room on the internet needs to know this browser's public address, which a STUN server tells it.
    const iceServers = url.protocol === 'wss:' ? [{urls: 'stun:stun.cloudflare.com:3478'}] : [];
    const peer = current.peer = new RTCPeerConnection({iceServers});
    const socket = current.socket = new WebSocket(url);
    current.timer = setTimeout(() => fail(current, 'no answer within 15 s'), 15000);
    current.channels = [0, 1, 2, 3, 4].map(id => {
      const channel = peer.createDataChannel(`boat-${id}`, {negotiated: true, id, ordered: reliable(id),
        ...(reliable(id) ? {} : {maxRetransmits: 0})});
      channel.binaryType = 'arraybuffer';
      channel.onopen = () => {
        if (link !== current || !current.channels.every(other => other.readyState === 'open')) return;
        clearTimeout(current.timer);
        current.open = true;
        events.push({kind: CONNECT});
        current.settle('');
      };
      channel.onmessage = ({data}) => receive(current, id, data);
      channel.onclose = () => fail(current, 'the room closed the connection');
      return channel;
    });
    // The room takes one offer with all addresses, but a STUN server that does not answer, or one
    // unusable network, must not hold up the others.
    const offer = late => {
      if (link !== current || current.offered) return;
      if (peer.iceGatheringState !== 'complete' && !late) return;
      current.offered = true;
      socket.send(peer.localDescription.sdp);
    };
    peer.onicegatheringstatechange = () => offer(false);
    peer.onconnectionstatechange = () => {
      if (peer.connectionState === 'failed') fail(current, 'no direct connection to the room is possible');
    };
    const attempt = step => step.catch(error => fail(current, error.message));
    socket.onopen = () => attempt(peer.createOffer()
      .then(description => peer.setLocalDescription(description))
      .then(() => { setTimeout(offer, 2000, true); offer(false); }));
    socket.onmessage = ({data}) => attempt(peer.setRemoteDescription({type: 'answer', sdp: data}));
    socket.onerror = () => { if (!current.open) fail(current, 'nothing answers there'); };
    socket.onclose = () => { if (!current.open) fail(current, 'the room refused the connection'); };
  }

  return {
    // Resolves to why the room at ADDRESS cannot be reached, or ''.
    connect(address) {
      this.close();
      events = [];
      return new Promise(settle => {
        const current = link = {settle, open: false};
        try {
          const url = new URL(address.includes('://') ? address : `ws://${address}`);
          if (!['ws:', 'wss:'].includes(url.protocol)) throw new Error('use a ws:// or wss:// address');
          start(current, url);
        } catch (error) {
          fail(current, error.message);
        }
      });
    },
    // The game does not wait: what it sent last gets a moment to leave.
    close() {
      const old = link;
      link = null;
      if (old) setTimeout(release, 250, old);
    },
    joined: () => link?.open === true,
    next: () => events.shift(),
    wait: milliseconds => events.length ? null : new Promise(resolve => {
      const timer = setTimeout(resolve, milliseconds);
      wake = () => { clearTimeout(timer); resolve(); };
    }),
    send(channel, data) {
      const current = link, out = current?.channels[channel];
      if (out?.readyState !== 'open') return false;
      if (out.bufferedAmount > MOST_BUFFERED) {
        if (!reliable(channel)) return true; // The next update replaces this one.
        fail(current, 'the connection is too slow');
        return false;
      }
      try {
        out.send(data);
        return true;
      } catch (error) {
        fail(current, error.message);
        return false;
      }
    },
  };
})();

// The public rooms, from the list that the page names.
Module.serverList = async () => {
  try {
    // Beside the page, whose other files may be in a directory of their own (tools/web/package.py).
    const list = new URL(document.querySelector('meta[name=servers]').content, location.href);
    const response = await fetch(list, {cache: 'no-store', signal: AbortSignal.timeout(5000)});
    return response.ok ? await response.text() : '';
  } catch (_) {
    return '';
  }
};
