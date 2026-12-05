class BlissPreview extends AudioWorkletProcessor {
    constructor() {
        super();
        this.engine = null;
        this.root = -1;
        this.step = -1;
        this.time = 0;
        this.round = 0;
        this.tapePos = 0;
        this.tape = null;
        this.playingStab = false;
        this.stabRoot = 48;
        this.delay = [new Float32Array(Math.ceil(sampleRate * .31)), new Float32Array(Math.ceil(sampleRate * .31))];
        this.delayHead = 0;
        this.phase = 0;
        this.wetMix = 0;
        this.filterL = this.filterR = 0;
        this.takes = Array.from({length: 2}, () => ({
            data: Array.from({length: 4}, () => new Float32Array(24 * sampleRate)),
            size: 0,
            root: 48
        }));
        this.write = 0;
        this.complete = -1;
        this.paint = 0;
        this.port.onmessage = event => {
            try { this.handle(event.data); }
            catch (error) { this.port.postMessage({error: error.message}); }
        };
    }

    handle(message) {
        if (message.binary) {
            this.engine = new WebAssembly.Instance(new WebAssembly.Module(message.binary)).exports;
            this.engine._initialize();
            this.engine.init(sampleRate);
            this.port.postMessage({ready: true});
        }
        if (message.controls) {
            Object.assign(this, message.controls);
            this.engine.tone(this.cutoff, this.end, this.drive, .18, this.attack, this.release,
                this.filter, this.follow, this.texture, this.readLevel);
            this.notes(false);
        }
        if (message.play !== undefined) {
            const previous = this.root;
            this.root = message.play;
            if (this.root >= 0) {
                this.stabRoot = this.root;
                this.playingStab = this.sampleMode === 'stab';
                if (previous < 0 && this.takes[this.write].size === 0) {
                    this.time = 0; this.round = 0; this.step = -1;
                    this.takes[this.write].root = this.root;
                }
                this.tapePos = 0;
            }
            this.notes(false);
        }
        if (message.read) this.port.postMessage({captured: !!this.engine.capture()});
        if (message.print) {
            if (this.complete >= 0) {
                const take = this.takes[this.complete];
                const base = message.wet ? 2 : 0;
                this.tape = {left: take.data[base].slice(0, take.size), right: take.data[base + 1].slice(0, take.size),
                    root: take.root, rate: sampleRate};
                this.tapePos = 0;
                this.port.postMessage({tape: this.tape});
            } else {
                this.port.postMessage({waiting: true});
            }
        }
        if (message.tape) {
            this.tape = message.tape;
            this.tapePos = 0;
        }
    }

    notes(retrigger) {
        if (!this.voicings) return;
        const chord = this.voicings[this.pattern[Math.max(0, this.step)]];
        if (this.stabs && this.step >= 0 && this.fraction > .45 && !retrigger) {
            this.engine.note(-1, ...chord, 0);
            return;
        }
        this.engine.note(this.root, this.bass ? chord[0] : -25, ...chord.slice(1), Number(retrigger));
    }

    tick(size) {
        const length = this.beats * 60 / this.tempo * sampleRate;
        const position = this.time / length;
        const next = Math.floor(position) % 4;
        const round = Math.floor(position / 4);
        this.fraction = position % 1;
        if (this.root >= 0 || this.takes[this.write].size > 0) {
            if (round !== this.round) {
                const take = this.takes[this.write];
                if (take.size >= 128 && take.size < take.data[0].length) {
                    this.complete = this.write;
                    this.write = 1 - this.write;
                    this.port.postMessage({round: true});
                }
                this.takes[this.write].size = 0;
                this.takes[this.write].root = this.root < 0 ? this.stabRoot : this.root;
                this.round = round;
                if (this.root < 0) return;
            }
            if (this.step !== next) {
                if (this.autoRead && this.step >= 0 && this.pattern[next] !== this.pattern[this.step])
                    this.engine.capture();
                this.step = next;
                this.released = false;
                this.notes(this.stabs);
            }
            if (this.stabs && !this.released && this.fraction > .45) {
                this.released = true;
                this.notes(false);
            }
            this.time += size;
        }
    }

    sample() {
        const take = this.tape;
        if (!take || this.sampleMode === 'off') return [0, 0];
        const stab = this.sampleMode === 'stab';
        if (stab ? !this.playingStab : this.root < 0) return [0, 0];
        const size = take.left.length;
        const start = stab ? Math.floor(this.slice * size / 4) : 0;
        const length = stab ? Math.min(Math.floor(size / 4), .72 * take.rate) : size;
        if (stab && this.tapePos >= length - 1) {
            this.playingStab = false;
            return [0, 0];
        }
        const index = Math.min(size - 2, start + Math.floor(this.tapePos));
        const frac = this.tapePos % 1;
        const env = stab ? Math.max(0, Math.min(1, this.tapePos / 100, (length - this.tapePos) / 160)) : 1;
        const fade = !stab && this.tapePos >= size - 120 ? (this.tapePos - size + 120) / 120 : 0;
        const head = Math.max(0, index - size + 120);
        const l = ((take.left[index] * (1 - frac) + take.left[index + 1] * frac) * (1 - fade) + fade * take.left[head]) * env;
        const r = ((take.right[index] * (1 - frac) + take.right[index + 1] * frac) * (1 - fade) + fade * take.right[head]) * env;
        const ratio = this.sampleMode === 'loop'
            ? size / (4 * this.beats * 60 / this.tempo * sampleRate)
            : take.rate / sampleRate * Math.pow(2, ((stab ? this.stabRoot : this.root) - take.root) / 12);
        this.tapePos += ratio;
        if (!stab && this.tapePos >= size - 1) this.tapePos = 120 + this.tapePos % (size - 1);
        return [l, r];
    }

    space(left, right) {
        this.wetMix += .003 * (this.depth - this.wetMix);
        this.phase = (this.phase + .31 / sampleRate) % 1;
        const wobble = Math.sin(this.phase * 2 * Math.PI) * .004;
        const size = this.delay[0].length;
        const tap = (channel, sec) => {
            const time = (this.delayHead + size - sec * sampleRate) % size;
            const i = Math.floor(time);
            return this.delay[channel][i] + (this.delay[channel][(i + 1) % size] - this.delay[channel][i]) * (time - i);
        };
        let l, r, feedback;
        if (this.fx === 0) {
            l = tap(0, .017 + wobble);
            r = tap(1, .024 - wobble);
            feedback = 0;
        } else if (this.fx === 1) {
            l = .63 * tap(1, .154) + .36 * tap(0, .073);
            r = .63 * tap(0, .223) + .36 * tap(1, .091);
            feedback = .49;
        } else {
            l = .42 * tap(1, .129 + wobble * .5) + .33 * tap(0, .209) + .19 * tap(1, .039);
            r = .42 * tap(0, .171 - wobble * .5) + .33 * tap(1, .271) + .19 * tap(0, .059);
            feedback = .63;
        }
        this.filterL += .19 * (l - this.filterL);
        this.filterR += .19 * (r - this.filterR);
        this.delay[0][this.delayHead] = left + this.filterL * feedback;
        this.delay[1][this.delayHead] = right + this.filterR * feedback;
        this.delayHead = (this.delayHead + 1) % size;
        return [left + this.wetMix * l, right + this.wetMix * r];
    }

    process(_input, outputs) {
        if (!this.engine || !this.voicings || outputs[0].length < 2) return true;
        const [left, right] = outputs[0];
        this.tick(left.length);
        const sweep = Math.min(1, +this.sweep + this.sweeps[Math.max(0, this.step)]);
        const start = this.engine.render(left.length, sweep, this.fraction || 0);
        const source = new Float32Array(this.engine.memory.buffer, start, 256);
        const take = this.takes[this.write];
        for (let i = 0; i < left.length; i++) {
            let l = source[i], r = source[i + 128];
            if (this.tape && this.sampleMode !== 'off') {
                const [a, b] = this.sample();
                const blend = this.sampleMode === 'layer' ? this.blend * sweep : this.blend;
                const synth = this.sampleMode === 'layer' ? 1 : 1 - blend;
                l = l * synth + a * blend;
                r = r * synth + b * blend;
            }
            const [a, b] = this.space(l, r);
            left[i] = a / (1 + .24 * Math.abs(a));
            right[i] = b / (1 + .24 * Math.abs(b));
            if ((this.root >= 0 || take.size > 0) && take.size < take.data[0].length) {
                take.data[0][take.size] = l;
                take.data[1][take.size] = r;
                take.data[2][take.size] = left[i];
                take.data[3][take.size++] = right[i];
            }
        }
        if (++this.paint === 16) {
            this.paint = 0;
            this.port.postMessage({step: Math.max(0, this.step), root: this.root, trace:
                [0, 1, 2, 3, 4].map(voice => this.engine.trace(voice))});
        }
        return true;
    }
}
registerProcessor('bliss-preview', BlissPreview);
