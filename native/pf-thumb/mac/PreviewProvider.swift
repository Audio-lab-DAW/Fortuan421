// task PF P7 (H37, lane O): the space-bar preview (Quick Look) of a Fortuan 4:2:1 song: preview/wide.png (1280 x 720) from the front of the file,
// or the square icon when an older save has no wide picture. A data-based Quick Look Preview extension (com.apple.quicklook.preview, macOS 12+).
import Foundation
import QuickLookUI
import UniformTypeIdentifiers

class PreviewProvider: QLPreviewProvider, QLPreviewingController {
    func providePreview(for request: QLFilePreviewRequest) async throws -> QLPreviewReply {
        let wide = PFZip.find(request.fileURL, "preview/wide.png")
        guard let png = wide ?? PFZip.find(request.fileURL, "preview/icon.png") else {
            throw NSError(domain: "Fortuan", code: 1, userInfo: [NSLocalizedDescriptionKey: "No picture in this song file"])
        }
        let size = wide != nil ? CGSize(width: 1280, height: 720) : CGSize(width: 512, height: 512)
        return QLPreviewReply(dataOfContentType: .png, contentSize: size) { _ in png }
    }
}
