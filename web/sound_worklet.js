// Plays the sound that web/shell.js sends ahead, on the browser's audio thread.
'use strict';
const REPORT = 512; // Frames between reports to the page.

registerProcessor('wake-sound', class extends AudioWorkletProcessor {
  constructor() {
    super();
    this.blocks = [];
    this.at = 0; // In the first block.
    this.played = 0;
    this.shortages = 0; // Times the page did not keep up.
    this.short = true; // Nothing has been sent yet, which is no shortage.
    this.quiet = 0;
    this.port.onmessage = event => this.blocks.push(event.data);
  }

  process(_, [output]) {
    const frames = output[0].length;
    let done = 0;
    while (done < frames && this.blocks.length) {
      const block = this.blocks[0], count = Math.min(frames - done, block[0].length - this.at);
      output.forEach((side, i) => side.set(block[i].subarray(this.at, this.at + count), done));
      done += count;
      this.at += count;
      if (this.at === block[0].length) {
        this.blocks.shift();
        this.at = 0;
      }
    }
    if (done < frames && !this.short) ++this.shortages;
    this.short = done < frames;
    this.played += done;
    this.quiet += frames;
    if (this.quiet >= REPORT) {
      this.quiet = 0;
      this.port.postMessage([this.played, this.shortages]);
    }
    return true;
  }
});
