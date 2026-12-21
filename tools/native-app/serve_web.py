#!/usr/bin/env python3
# task NUI stage 3: serves the browser (WASM) build of Fortuan Native on localhost with the right types and no caching.
#   python3 tools/native-app/serve_web.py <web build dir> [port, default 8766]
import functools
import http.server
import sys


class Handler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map,
                      '.wasm': 'application/wasm', '.js': 'text/javascript', '.data': 'application/octet-stream'}

    def end_headers(self):
        self.send_header('Cache-Control', 'no-store')  # a rebuild shows at the next reload
        super().end_headers()

    def log_message(self, *args):
        pass


def main():
    root = sys.argv[1]
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 8766
    srv = http.server.ThreadingHTTPServer(('127.0.0.1', port), functools.partial(Handler, directory=root))
    print('Fortuan Native browser preview: http://localhost:%d/' % port, flush=True)
    srv.serve_forever()


if __name__ == '__main__':
    main()
