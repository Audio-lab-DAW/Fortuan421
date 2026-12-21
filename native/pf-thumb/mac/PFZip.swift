// task PF P7 (H37, lane O): the same front-of-file walk as ../pf_zip.h, in Swift for the Mac extensions.
// A .421 starts with stored parts: mimetype, preview/icon.png, preview/wide.png (spec section 2, Opus review 1). Reads at most the first
// 1 MB, walks at most 8 local headers, accepts only stored parts without a data descriptor, checks the CRC. Knows nothing of the song.
import Foundation
import zlib

enum PFZip {
    static let mime = "application/x-fortuan-song"
    static func find(_ url: URL, _ name: String) -> Data? {
        guard let fh = try? FileHandle(forReadingFrom: url) else { return nil }
        defer { try? fh.close() }
        guard let b = try? fh.read(upToCount: 1 << 20) else { return nil }
        return find(in: b, name)
    }
    static func find(in d: Data, _ name: String) -> Data? {
        let b = [UInt8](d), n = b.count, want = Array(name.utf8)
        func u16(_ o: Int) -> Int { Int(b[o]) | Int(b[o + 1]) << 8 }
        func u32(_ o: Int) -> UInt32 { UInt32(b[o]) | UInt32(b[o + 1]) << 8 | UInt32(b[o + 2]) << 16 | UInt32(b[o + 3]) << 24 }
        var o = 0
        for k in 0..<8 {
            guard n >= 30, o <= n - 30, u32(o) == 0x04034b50 else { return nil }
            let fl = u16(o + 6), m = u16(o + 8), nl = u16(o + 26), xl = u16(o + 28)
            let crc = u32(o + 14), cs = u32(o + 18), us = u32(o + 22)
            guard fl & 8 == 0, m == 0, cs == us, cs != 0xFFFFFFFF else { return nil }
            let dat = o + 30 + nl + xl, len = Int(cs)
            guard dat <= n, len <= n - dat else { return nil }
            let nm = Array(b[(o + 30)..<(o + 30 + nl)])
            if k == 0 && !(nm == Array("mimetype".utf8) && Array(b[dat..<(dat + len)]) == Array(mime.utf8)) { return nil }
            if nm == want {
                let part = Data(b[dat..<(dat + len)])
                let c = part.withUnsafeBytes { p in UInt32(crc32(0, p.bindMemory(to: Bytef.self).baseAddress, uInt(len))) }
                return c == crc ? part : nil
            }
            o = dat + len
        }
        return nil
    }
}
