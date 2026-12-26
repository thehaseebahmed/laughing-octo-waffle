import http.server, sys, time
class Slow(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        time.sleep(1.5)
        self.send_response(200); self.end_headers(); self.wfile.write(open(sys.argv[1], "rb").read())
http.server.HTTPServer(("127.0.0.1", 8797), Slow).serve_forever()
