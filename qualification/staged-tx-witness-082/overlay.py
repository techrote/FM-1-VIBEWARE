# Opt-in private test-host extension. MIT upstream notice:
# Copyright (c) 2026 Joakim Eriksson. See pinned upstream LICENSE.
import hashlib, sys
from pathlib import Path
p=Path(sys.argv[1])/'crates/fm1-soc/src/usb.rs'
b=p.read_bytes()
assert hashlib.sha1(b'blob %d\0'%len(b)+b).hexdigest()=='37c14472bb9258eb7e92e6cd07856b865bf0c374'
s=b.decode()
def edit(a,z):
    global s
    assert s.count(a)==1, a
    s=s.replace(a,z,1)
edit('    ctl: Option<Ctl>,','''    ctl: Option<Ctl>,
    config_probe: Option<Option<u8>>,
    config_probe_result: Option<Result<Vec<u8>, String>>,
    config_probe_deconfigured: bool,''')
edit('''    pub fn product(&self) -> Option<&str> {
        (self.host == HostState::Configured).then_some(self.product.as_str())
    }''','''    pub fn product(&self) -> Option<&str> {
        (self.host == HostState::Configured && !self.config_probe_deconfigured).then_some(self.product.as_str())
    }
    pub fn config_probe_start(&mut self, value: Option<u8>) -> bool {
        if self.host != HostState::Configured || !self.cable || self.ctl.is_some()
            || self.config_probe.is_some() || self.config_probe_result.is_some()
            || self.audio_want.is_some() || !self.out_q.is_empty() || !self.in_q.is_empty()
            || !self.rx_sysex.is_empty() || value.is_some_and(|v| v > 1) { return false; }
        let (setup, want) = match value {
            Some(v) => ([0, 9, v, 0, 0, 0, 0, 0], 0),
            None => ([0x80, 8, 0, 0, 0, 0, 1, 0], 1),
        };
        self.ctl = Some(Ctl { setup, want, ..Default::default() });
        self.config_probe = Some(value);
        true
    }
    pub fn config_probe_take(&mut self) -> Option<Result<Vec<u8>, String>> {
        self.config_probe_result.take()
    }
    fn config_probe_frame(&mut self, dma: &mut dyn Dma) {
        let Some(request) = self.config_probe else { return };
        match self.control(dma) {
            Ok(None) => {},
            Ok(Some(bytes)) => {
                self.config_probe = None;
                if let Some(v) = request { self.config_probe_deconfigured = v == 0; }
                self.config_probe_result = Some(Ok(bytes));
            }
            Err(e) => {
                self.ctl = None;
                self.config_probe = None;
                self.config_probe_result = Some(Err(e));
            }
        }
    }''')
edit('''                self.host = HostState::Detached;
                self.ctl = None;''','''                self.host = HostState::Detached;
                self.ctl = None;
                self.config_probe_deconfigured = false;
                if self.config_probe.take().is_some() {
                    self.config_probe_result = Some(Err("detached during configuration probe".into()));
                }''')
edit('''            HostState::Configured => {
                self.midi_frame(dma);
                self.audio_frame(dma);
            }''','''            HostState::Configured => {
                if self.config_probe.is_some() { self.config_probe_frame(dma); }
                else if !self.config_probe_deconfigured {
                    self.midi_frame(dma);
                    self.audio_frame(dma);
                }
            }''')
edit('''                self.host = HostState::Configured;
                self.ctl = None;''','''                self.host = HostState::Configured;
                self.ctl = None;
                self.config_probe_deconfigured = false;''')
# Only host-side polling is withheld. Observe the real emulated endpoint's
# TX-ready bit; never write guest memory or endpoint state.
edit('    config_probe: Option<Option<u8>>,','''    config_probe: Option<Option<u8>>,
    witness_hold_midi_in: bool,''')
edit('    pub fn config_probe_take(&mut self)', '''    pub fn witness_hold_midi_in(&mut self, hold: bool) {
        self.witness_hold_midi_in = hold;
    }
    pub fn witness_midi_in_ready(&self) -> bool {
        let n = (self.midi_in_ep & 0xf) as usize;
        n > 0 && n < NEP && self.ep[n].tx_rdy
    }
    pub fn config_probe_take(&mut self)''')
edit('        if self.midi_in_ep != 0 {','        if self.midi_in_ep != 0 && !self.witness_hold_midi_in {')
p.write_text(s)
