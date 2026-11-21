#!/usr/bin/env python3
"""Serve/run the isolated AM0 browser probe; SDK files stay in ignored build output."""
import argparse
import functools
import http.server
import json
import math
import threading
from pathlib import Path
from playwright.sync_api import sync_playwright

parser = argparse.ArgumentParser()
parser.add_argument('--directory', type=Path, default=Path('build/music-am0-web'))
parser.add_argument('--executable', required=True)
parser.add_argument('--capacity', action='store_true', help='Run offline repeated graph capacity check')
parser.add_argument('--device-rate', type=int, choices=[44100, 48000],
                    help='Request this AudioContext rate to exercise device resampling')
args = parser.parse_args()
handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(args.directory))
with http.server.ThreadingHTTPServer(('127.0.0.1', 0), handler) as server:
    threading.Thread(target=server.serve_forever, daemon=True).start()
    with sync_playwright() as p:
        browser = p.chromium.launch(executable_path=args.executable, headless=True,
                                   args=['--autoplay-policy=no-user-gesture-required'])
        page = browser.new_page()
        if args.device_rate:
            page.add_init_script("""
                const BaseAudioContext = window.AudioContext;
                window.AudioContext = new Proxy(BaseAudioContext, {
                    construct(target, args) {
                        return new target({...args[0], sampleRate: %d});
                    }
                });
            """ % args.device_rate)
        errors = []
        page.on('pageerror', lambda error: errors.append(str(error)))
        suffix = 'capacity.html' if args.capacity else ''
        page.goto(f'http://127.0.0.1:{server.server_port}/{suffix}')
        page.click('#start')
        page.wait_for_function('window.musicAM0Result || window.musicAM0Error', timeout=180000 if args.capacity else 30000)
        result = page.evaluate('window.musicAM0Result')
        assert not errors, errors
        assert not page.evaluate('window.musicAM0Error'), page.evaluate('window.musicAM0Error')
        assert result, 'Probe returned no result'
        if args.capacity:
            assert result['finite'] and result['cleanupSilent'], result
            assert result['cycles'] == 64 and result['corners'] == 32, result
            assert result['latterMaxHeapBytes'] == result['latterMinHeapBytes'], result
            result['withinProposedBudget'] = result['maxHeapBytes'] <= result['budgetBytes']
            assert result['withinProposedBudget'], result
            result['browser'] = browser.version
            print(json.dumps(result, indent=2))
        else:
            result['beforeRaylibContexts'] = page.evaluate('window.musicAM0BeforeRaylib')
            assert result['beforeRaylibContexts'] == [], result
            assert result['contextStates'].count('running') == 1, result
            assert result['deviceSampleRate'] > 0, result
            if args.device_rate:
                assert result['deviceSampleRate'] == args.device_rate, result
            assert result['sourceSampleRate'] == 48000, result
            assert result['frames'] >= result['deviceSampleRate'] * 2, result
            assert page.locator('#start').is_disabled()
            page.evaluate("document.getElementById('start').click()")
            assert page.locator('script[src="music_am0_web.js"]').count() == 1
            assert 0 < result['musicPeak'] < 1, result
            assert 0 < result['mixedPeak'] < 1, result
            assert result['mixed997Amplitude'] > .02, result
            assert result['music997Amplitude'] < result['mixed997Amplitude'] / 4, result
            assert all(math.isfinite(result[key]) for key in
                       ['musicEnergy', 'mixedEnergy', 'mixedPeak']), result
            result['sunvoxVersion'] = page.evaluate('window.musicAM0Version')
            result['browser'] = browser.version
            print(json.dumps(result, indent=2))
        browser.close()
    server.shutdown()
