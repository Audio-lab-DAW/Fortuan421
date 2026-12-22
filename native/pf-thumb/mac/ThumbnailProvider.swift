// task PF P7 (H37, lane O): the Finder thumbnail of a Fortuan 4:2:1 song: the picture the app stored at the front of the file at each Save
// (preview/icon.png: title, BPM, key, length, tracks, a small map of the song). A Quick Look Thumbnail extension (com.apple.quicklook.thumbnail).
import AppKit
import QuickLookThumbnailing

class ThumbnailProvider: QLThumbnailProvider {
    override func provideThumbnail(for request: QLFileThumbnailRequest, _ handler: @escaping (QLThumbnailReply?, Error?) -> Void) {
        guard let png = PFZip.find(request.fileURL, "preview/icon.png"), let img = NSImage(data: png), img.size.width > 0, img.size.height > 0 else {
            handler(nil, NSError(domain: "Fortuan", code: 1, userInfo: [NSLocalizedDescriptionKey: "No picture in this song file"])); return
        }
        let m = request.maximumSize, s = min(m.width / img.size.width, m.height / img.size.height)
        let size = CGSize(width: max(1, img.size.width * s), height: max(1, img.size.height * s))
        handler(QLThumbnailReply(contextSize: size, currentContextDrawing: { () -> Bool in
            img.draw(in: CGRect(origin: .zero, size: size)); return true
        }), nil)
    }
}
