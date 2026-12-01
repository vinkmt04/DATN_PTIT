# BÁO CÁO ĐỒ ÁN TỐT NGHIỆP ĐẠI HỌC

## DANH MỤC THUẬT NGỮ VÀ TỪ VIẾT TẮT

| Thuật ngữ / Viết tắt | Tên đầy đủ tiếng Anh | Giải thích ngắn gọn |
| :--- | :--- | :--- |
| 6LoWPAN | IPv6 over Low-Power Wireless Personal Area Networks | Lớp thích ứng truyền gói IPv6 qua chuẩn mạng công suất thấp IEEE 802.15.4 |
| AI | Artificial Intelligence | Trí tuệ nhân tạo |
| API | Application Programming Interface | Giao diện lập trình ứng dụng |
| CNN | Convolutional Neural Network | Mạng nơ-ron tích chập |
| CoAP | Constrained Application Protocol | Giao thức truyền tin gọn nhẹ ở tầng ứng dụng cho thiết bị IoT |
| DMA | Direct Memory Access | Cơ chế truyền dữ liệu trực tiếp giữa ngoại vi và bộ nhớ không qua CPU |
| DSP | Digital Signal Processing | Xử lý tín hiệu số |
| DTLS | Datagram Transport Layer Security | Giao thức bảo mật kênh truyền cho gói tin UDP |
| FFT | Fast Fourier Transform | Biến đổi Fourier nhanh chuyển tín hiệu từ miền thời gian sang tần số |
| FTD | Full Thread Device | Thiết bị Thread đầy đủ chức năng, có khả năng định tuyến chuyển tiếp |
| HTTP / HTTPS | Hypertext Transfer Protocol / Secure | Giao thức truyền tải siêu văn bản / phiên bản bảo mật TLS |
| I2S | Inter-IC Sound | Chuẩn giao tiếp nối tiếp truyền dữ liệu âm thanh số |
| IEEE 802.15.4 | Institute of Electrical and Electronics Engineers 802.15.4 | Chuẩn lớp vật lý và lớp liên kết dữ liệu cho mạng không dây tầm ngắn |
| INT8 | 8-bit Integer | Định dạng số nguyên có dấu 8 bit dùng cho mô hình lượng tử hóa |
| IoT | Internet of Things | Internet vạn vật |
| JSON | JavaScript Object Notation | Định dạng trao đổi dữ liệu văn bản có cấu trúc khóa giá trị |
| KWS | Keyword Spotting | Bài toán phát hiện từ khóa đánh thức và nhận dạng khẩu lệnh ngắn |
| LLM | Large Language Model | Mô hình ngôn ngữ lớn |
| LVGL | Light and Versatile Graphics Library | Thư viện đồ họa nhúng mã nguồn mở cho màn hình điều khiển |
| MEMS | Micro-Electro-Mechanical Systems | Hệ thống vi cơ điện tử dùng chế tạo cảm biến và micro số |
| MFCC | Mel-Frequency Cepstral Coefficients | Hệ số cepstral theo thang tần số Mel dùng làm đặc trưng tiếng nói |
| ML-EID | Mesh-Local Endpoint Identifier | Địa chỉ IPv6 định danh cố định của nút đầu cuối trong mạng Thread |
| MQTT | Message Queuing Telemetry Transport | Giao thức truyền tin theo mô hình xuất bản và đăng ký cho IoT |
| NLU | Natural Language Understanding | Khả năng phân tích ý định và thực thể trong câu nói tự nhiên |
| NVS | Non-Volatile Storage | Vùng nhớ lưu trữ cấu hình và trạng thái bền vững khi mất điện |
| OTBR | OpenThread Border Router | Bộ định tuyến biên kết nối mạng Thread Mesh với mạng IP bên ngoài |
| PCM | Pulse Code Modulation | Định dạng dữ liệu âm thanh số không nén |
| PSRAM | Pseudo-Static Random-Access Memory | Bộ nhớ RAM gắn ngoài dung lượng lớn trên vi điều khiển |
| PWM | Pulse-Width Modulation | Điều chế độ rộng xung |
| QR | Quick Response | Mã ma trận hai chiều dùng quét thông tin kết nối nhanh |
| RCP | Radio Co-Processor | Vi điều khiển phụ chuyên xử lý lớp vô tuyến Thread |
| RLOC16 | Routing Locator 16-bit | Địa chỉ định tuyến ngắn 16 bit thay đổi theo cấu trúc cây mạng Thread |
| RPC | Remote Procedure Call | Cơ chế gọi lệnh điều khiển từ xa từ nền tảng đám mây |
| SoftAP | Software-Enabled Access Point | Chế độ phát Wi-Fi tạm thời trên thiết bị để cấu hình mạng ban đầu |
| SPI | Serial Peripheral Interface | Chuẩn giao tiếp nối tiếp đồng bộ tốc độ cao |
| SRAM | Static Random-Access Memory | Bộ nhớ RAM tĩnh tốc độ cao bên trong vi điều khiển |
| SRP | Service Registration Protocol | Giao thức đăng ký tên và dịch vụ tự động trong mạng Thread |
| TLS / WSS | Transport Layer Security / WebSocket Secure | Giao thức bảo mật tầng giao vận và kênh WebSocket mã hóa |
| UART | Universal Asynchronous Receiver-Transmitter | Chuẩn truyền thông nối tiếp bất đồng bộ |
| VAD | Voice Activity Detection | Thuật toán nhận biết đoạn âm thanh có tiếng nói |

---

# CHƯƠNG 1: TỔNG QUAN VÀ CƠ SỞ LÝ THUYẾT

Chương 1 trình bày cơ sở lý thuyết và bức tranh tổng quan về các công nghệ sử dụng trong đồ án, bao gồm kiến trúc hệ thống IoT và mạng không dây Thread Mesh, đặc điểm của trí tuệ nhân tạo tại biên và dịch vụ AI đám mây theo hướng tích hợp ứng dụng, bài toán thu nhận và nhận dạng giọng nói cùng các giao thức truyền thông và nền tảng quản lý IoT Cloud. Đây là cơ sở kỹ thuật để phân tích yêu cầu và thiết kế chi tiết hệ thống ở Chương 2.

## 1.1. Tổng quan về hệ thống IoT và mạng Thread Mesh

### 1.1.1. Tổng quan về hệ thống IoT

Cùng với sự phát triển của các dòng vi điều khiển tiêu thụ điện năng thấp, cảm biến bán dẫn giá thành rẻ và truyền thông không dây băng tần 2.4 GHz, ngày càng nhiều thiết bị vật lý quen thuộc trong đời sống được kết nối vào mạng Internet. Xu hướng này hình thành nên hệ thống Internet vạn vật, kết nối các đối tượng vật lý tích hợp cảm biến, thiết bị điều khiển và bộ xử lý nhúng nhằm tự động thu thập thông số môi trường, trao đổi dữ liệu qua mạng và phối hợp thực hiện tác vụ điều khiển với ít sự can thiệp thủ công từ con người. Thay vì để từng công tắc hay cảm biến hoạt động rời rạc, một hệ thống IoT hoàn chỉnh cho phép theo dõi trạng thái thực tế từ xa, lưu trữ lịch sử đo đạc và điều khiển thiết bị linh hoạt theo nhu cầu sử dụng.

Trong các giáo trình và tài liệu chuyên ngành về mạng cảm biến không dây và IoT, kiến trúc tổng quát của một hệ thống IoT thường được chia thành bốn khối chức năng liên kết từ thiết bị ngoài hiện trường đến giao diện ứng dụng người dùng như minh họa ở Hình 1.1 và phân tầng giao thức chi tiết trong Hình 1.2.

![Hình 1.1: Mô hình kiến trúc tổng quát bốn khối của hệ thống IoT](report_assets/reference_images/Hinh_1.1_ref_IoT_Overview.png)

*Hình 1.1: Mô hình kiến trúc tổng quát bốn khối chức năng của hệ thống IoT (Nguồn: Wikimedia Commons).*

Ở tầng dưới cùng là tầng vật lý nơi tập trung các cảm biến đo đạc thông số môi trường như nhiệt độ, độ ẩm, ánh sáng cùng các thiết bị chấp hành đóng ngắt hoặc điều chỉnh tải điện và khối vi điều khiển giao tiếp trực tiếp với chúng. Dữ liệu từ tầng thiết bị được chuyển qua tầng mạng, bao gồm các kết nối không dây tầm ngắn công suất thấp, thiết bị định tuyến trung tâm và mạng Wi-Fi hoặc Ethernet kết nối ra Internet theo chuẩn IP. Tiếp theo, tầng xử lý dữ liệu trên nền tảng máy chủ đảm nhận tiếp nhận bản tin từ nhiều thiết bị, lưu trữ dữ liệu chuỗi thời gian, chạy các tác vụ phân tích thông minh và cập nhật trạng thái thiết bị. Trên cùng là tầng ứng dụng cung cấp giao diện web hoặc ứng dụng di động giúp người dùng theo dõi thông số và ra lệnh điều khiển trong thực tế.

![Hình 1.2: Phân tầng công nghệ và giao thức từ thiết bị mạng tới lớp ứng dụng](report_assets/reference_images/Hinh_1.1_ref_WoT_Layers.png)

*Hình 1.2: Mô hình phân tầng giao thức từ thiết bị vật lý tới ứng dụng người dùng (Nguồn: Wikimedia Commons).*

Đối với môi trường nhà thông minh dân dụng, các cảm biến và công tắc thường nằm rải rác qua nhiều phòng có tường ngăn cách. Nếu toàn bộ thiết bị đều kết nối trực tiếp vào bộ phát Wi-Fi theo mô hình hình sao, mạng dễ gặp tình trạng quá tải kết nối đồng thời, tiêu hao năng lượng lớn và mất sóng ở các vị trí khuất. Vì vậy, phần kết nối cục bộ cần một chuẩn mạng lưới không dây tiêu thụ điện thấp, có khả năng chuyển tiếp đa chặng và tự tìm đường khi một nút gặp sự cố, dẫn đến việc lựa chọn mạng Thread Mesh trình bày ở mục 1.1.2.

### 1.1.2. Tổng quan về mạng Thread Mesh

Thread là giao thức mạng lưới không dây công suất thấp sử dụng địa chỉ IPv6 trực tiếp tới từng thiết bị, chạy trên nền lớp vật lý và lớp liên kết dữ liệu chuẩn IEEE 802.15.4 ở băng tần 2.4 GHz với tốc độ danh định 250 kbps. Ưu điểm lớn của Thread so với các công nghệ mạng cảm biến truyền thống là tích hợp chuẩn IPv6 ngay trong mạng nội bộ mà không cần bộ chuyển đổi giao thức phức tạp ở tầng ứng dụng, nhờ vậy các nút thiết bị dễ dàng trao đổi dữ liệu thống nhất với hệ thống mạng gia đình và Internet.

Trong một mạng Thread, mỗi thiết bị đảm nhận một vai trò cụ thể tùy thuộc nguồn cấp điện và nhiệm vụ định tuyến như thể hiện trong Hình 1.3. Nhóm thiết bị đầy đủ chức năng FTD luôn bật bộ thu phát sóng để duy trì bảng định tuyến và chuyển tiếp gói tin đa chặng, trong đó gồm các bộ định tuyến và duy nhất một thiết bị dẫn đầu điều phối chung cấu trúc mạng. Một số nút có khả năng nâng cấp thành bộ định tuyến khi cấu trúc mạng thay đổi hoặc khi có nút trung gian bị mất điện, tạo khả năng tự phục hồi đường truyền không phụ thuộc vào một điểm điều khiển đơn lẻ. Ở biên mạng, bộ định tuyến biên OTBR đảm nhận cầu nối hai chiều giữa mạng Thread Mesh với mạng Wi-Fi hoặc Ethernet và quản lý quá trình cấp phép cho thiết bị mới gia nhập mạng.

![Hình 1.3: Vai trò và phân loại thiết bị trong mạng Thread Mesh](report_assets/reference_images/Hinh_1.2_ref_OpenThread_Roles.png)

*Hình 1.3: Mô hình vai trò các loại nút thiết bị trong mạng Thread Mesh (Nguồn: OpenThread).*

Khi đường truyền vô tuyến bị gián đoạn tạm thời hoặc một nút trung gian mất điện khiến mạng bị chia cắt thành hai vùng tách rời, giao thức Thread cho phép mỗi phân vùng tự bầu chọn lại thiết bị dẫn đầu để duy trì hoạt động nội bộ, sau đó tự động hợp nhất lại thành một mạng thống nhất khi kết nối phục hồi như minh họa ở Hình 1.4.

![Hình 1.4: Cơ chế chia tách và tự phục hồi phân vùng mạng Thread](report_assets/reference_images/Hinh_1.2_ref_OpenThread_Partitions.png)

*Hình 1.4: Cơ chế tự chia tách và hợp nhất phân vùng mạng khi mất hoặc khôi phục kết nối (Nguồn: OpenThread).*

So với các kết nối không dây quen thuộc trong nhà thông minh, Wi-Fi có băng thông lớn phù hợp truyền âm thanh và hình ảnh nhưng tốn điện và giới hạn số thiết bị trên cùng bộ phát. Bluetooth Mesh tiết kiệm năng lượng nhưng truyền tin theo kiểu phát tràn gói nên dễ nghẽn kênh khi mở rộng quy mô và thiếu hỗ trợ định tuyến IPv6 gốc. Zigbee thiết lập mạng lưới ổn định nhưng phụ thuộc vào một nút điều phối duy nhất và không dùng chung địa chỉ IP với Internet. Nhờ cơ chế tự động định tuyến lại, mã hóa AES-128 ở lớp liên kết và quy trình xác thực mật mã DTLS chặt chẽ, Thread Mesh rất phù hợp làm mạng kết nối các nút công tắc, đèn và cảm biến trong nhà thông minh.

---

## 1.2. Trí tuệ nhân tạo tại biên và đám mây

### 1.2.1. Trí tuệ nhân tạo tại biên

Theo mô hình xử lý dữ liệu tập trung truyền thống, toàn bộ tín hiệu thô thu được từ cảm biến hoặc micro phải đẩy qua Internet lên máy chủ đám mây để phân tích rồi mới gửi kết quả phản hồi về thiết bị. Kiến trúc này bộc lộ ba nhược điểm rõ rệt đối với các ứng dụng tương tác thời gian thực: độ trễ phản hồi phụ thuộc lớn vào chất lượng đường truyền Internet, băng thông mạng liên tục bị chiếm dụng bởi dữ liệu thô, và toàn bộ hệ thống sẽ ngừng hoạt động ngay khi mất mạng. Trí tuệ nhân tạo tại biên giải quyết trực tiếp bài toán này bằng cách đưa mô hình học máy đã huấn luyện xuống thực thi suy luận ngay trên phần cứng xử lý đặt cạnh nguồn phát sinh dữ liệu.

Trên phân khúc vi điều khiển nhỏ gọn không có bộ xử lý đồ họa rời, nhánh học máy kích thước siêu nhỏ TinyML hướng tới vận hành mạng nơ-ron sâu trong giới hạn tài nguyên rất chật hẹp, thường chỉ có vài trăm kilobyte SRAM nội và vài megabyte bộ nhớ Flash lưu chương trình. Một mô hình học sâu muốn chạy ổn định và kịp thời gian thực trong môi trường này phải trải qua bước tối ưu hóa kiến trúc và nén dữ liệu trước khi biên dịch như minh họa ở Hình 1.5.

![Hình 1.5: Các kỹ thuật tối ưu và nén mạng nơ-ron cho thiết bị biên](report_assets/reference_images/Hinh_1.3_ref_NN_Compression_Quantization.png)

*Hình 1.5: Các kỹ thuật nén mô hình học sâu (cắt tỉa liên kết, lượng tử hóa trọng số và giảm chiều dữ liệu) cho hệ thống nhúng (Nguồn: Wikimedia Commons).*

Kỹ thuật cắt tỉa loại bỏ các liên kết trọng số gần bằng không ít ảnh hưởng tới độ chính xác đầu ra, trong khi kỹ thuật lượng tử hóa chuyển toàn bộ trọng số và giá trị tính toán trung gian từ số thực dấu phẩy động 32 bit FP32 sang số nguyên có dấu 8 bit INT8. Quá trình lượng tử hóa giúp giảm xấp xỉ bốn lần dung lượng bộ nhớ Flash và RAM cần thiết, đồng thời cho phép bộ xử lý dùng các phép toán số nguyên tốc độ cao hoặc tập lệnh vectơ song song để rút ngắn mạnh thời gian suy luận. Song song đó, trình biên dịch tối ưu cho vi điều khiển biên dịch thẳng đồ thị tính toán của mô hình thành mã nguồn C++ tĩnh, loại bỏ lớp thông dịch cồng kềnh lúc chạy nên tiết kiệm đáng kể bộ nhớ RAM đỉnh và giảm độ trễ thực thi như số liệu so sánh ở Hình 1.6.

![Hình 1.6: So sánh hiệu năng giữa mô hình lượng tử hóa INT8 tối ưu và mô hình FP32](report_assets/reference_images/Hinh_1.3_ref_EON_Compiler_RAM.png)

*Hình 1.6: Hiệu quả giảm mạnh bộ nhớ RAM tiêu thụ và thời gian suy luận khi lượng tử hóa INT8 bằng EON Compiler so với FP32 (Nguồn: Edge Impulse).*

Qua các kỹ thuật tối ưu này, trí tuệ nhân tạo tại biên mang lại tốc độ phản hồi nhanh ở mức vài chục mili giây, đảm bảo thiết bị luôn vận hành độc lập khi mất Internet và bảo vệ quyền riêng tư do dữ liệu âm thanh sinh hoạt không bị gửi ra ngoài. Đổi lại, kích thước mô hình bị giới hạn khiến AI tại biên chỉ phù hợp cho các bài toán phân loại cố định cỡ nhỏ như phát hiện từ khóa hay phân loại tập khẩu lệnh đóng, không đủ khả năng hiểu ngữ cảnh phức tạp hay đối thoại tự do.

### 1.2.2. Trí tuệ nhân tạo đám mây

Khác với các mô hình rút gọn chạy trực tiếp trên vi điều khiển, trí tuệ nhân tạo đám mây khai thác các dịch vụ mô hình ngôn ngữ lớn và đa phương thức được triển khai sẵn trên cụm máy chủ đám mây hiệu năng cao. Thay vì phải tự xây dựng hay huấn luyện những mạng nơ-ron hàng tỷ tham số vốn vượt quá khả năng của thiết bị nhúng, hệ thống IoT tiếp cận năng lực hiểu tiếng nói tự nhiên và suy luận ngữ cảnh thông qua các giao diện lập trình ứng dụng API trực tuyến.

Về mặt ứng dụng, các dịch vụ AI đám mây thế hệ mới tiếp nhận trực tiếp luồng âm thanh hội thoại, hiểu được cách diễn đạt đa dạng bằng tiếng Việt, duy trì ngữ cảnh hỏi đáp xuyên suốt nhiều lượt trò chuyện và trả về trực tiếp giọng nói phản hồi tự nhiên qua một kết nối thời gian thực duy nhất thay vì phải ghép rời ba bước nhận dạng giọng nói, phân tích văn bản và tổng hợp âm thanh vốn làm cộng dồn độ trễ. Điểm quan trọng nhất khi tích hợp vào hệ thống điều khiển là cơ chế gọi hàm công cụ theo mô hình minh họa ở Hình 1.7.

![Hình 1.7: Quy trình gọi hàm điều khiển khi tích hợp dịch vụ AI đám mây qua API](report_assets/reference_images/Hinh_1.4_ref_Google_Function_Calling.png)

*Hình 1.7: Nguyên lý giao tiếp giữa thiết bị ứng dụng và dịch vụ AI đám mây thông qua cơ chế gọi hàm API (Nguồn: Google Developers).*

Hình 1.7 minh họa rõ chu trình gọi hàm qua API: khi thiết lập phiên làm việc, thiết bị trung tâm khai báo sẵn danh sách các chức năng điều khiển và tra cứu được phép thực thi. Khi nhận câu nói của người dùng, mô hình đám mây tự phân tích ý định; nếu câu nói mang yêu cầu điều khiển thiết bị hoặc hỏi thông số phòng, dịch vụ trả về yêu cầu gọi đúng tên hàm kèm bộ tham số tương ứng. Thiết bị ứng dụng thực thi tác vụ phần cứng thực tế, gửi kết quả trở lại API để dịch vụ tổng hợp thành câu phản hồi tiếng Việt chính xác. Điều này giúp phần mềm nhúng không cần tự xử lý ngữ pháp phức tạp mà vẫn điều khiển thiết bị theo ngôn ngữ tự nhiên. Hạn chế của hướng tiếp cận này là phụ thuộc vào kết nối Internet ổn định, phát sinh độ trễ truyền dẫn mạng và chi phí sử dụng dịch vụ theo lưu lượng, do đó không hợp lý nếu đẩy toàn bộ âm thanh sinh hoạt hàng ngày lên máy chủ.

### 1.2.3. Kết hợp trí tuệ nhân tạo tại biên và đám mây

Từ phân tích đặc tính kỹ thuật ở hai mục trên, có thể thấy trí tuệ nhân tạo tại biên và trí tuệ nhân tạo đám mây bổ trợ lẫn nhau để giải quyết bài toán cân bằng giữa độ trễ, khả năng chạy ngoại tuyến, chi phí băng thông và sự thông minh trong giao tiếp. Nếu hệ thống chỉ đặt AI tại biên thì phản hồi nhanh và không cần Internet, nhưng trải nghiệm người dùng bị giới hạn vào vài mẫu câu ngắn. Ngược lại, nếu đẩy mọi tín hiệu lên đám mây thì lãng phí băng thông, tăng độ trễ các thao tác đóng ngắt đơn giản và ngừng hoạt động mỗi khi mạng Internet gián đoạn.

Do đó, mô hình điện toán phân tầng kết hợp giữa biên và đám mây được áp dụng rộng rãi trong các hệ thống IoT thông minh hiện đại như minh họa trong Hình 1.8.

![Hình 1.8: Mô hình phân tầng kết hợp xử lý tại biên và đám mây](report_assets/reference_images/Hinh_1.5_ref_Edge_Cloud_Paradigm.png)

*Hình 1.8: Mô hình kiến trúc phân tầng giữa thiết bị đầu cuối, tầng xử lý tại biên và dịch vụ đám mây (Nguồn: Wikimedia Commons).*

Trên Hình 1.8, nút xử lý tại biên đóng vai trò lớp xử lý đầu tiên đặt gần người dùng để đảm nhận các tác vụ thời gian thực và sàng lọc dữ liệu ban đầu. Trong ứng dụng điều khiển bằng giọng nói, tầng biên luôn chạy thường trực ở mức công suất thấp để lắng nghe từ khóa kích hoạt, loại bỏ khoảng lặng hay tạp âm nền và thực thi ngay các khẩu lệnh điều khiển cơ bản hàng ngày không cần kết nối Internet. Chỉ khi xác định câu nói mang ngữ nghĩa phức tạp, chứa yêu cầu tinh chỉnh tham số hoặc hỏi đáp mở rộng vượt quá tập lệnh biên, thiết bị mới mở luồng truyền dữ liệu lên dịch vụ AI đám mây qua API để xử lý rồi nhận phản hồi trả về. Cách phân chia tải này tối ưu đồng thời tốc độ đáp ứng, tính bảo mật riêng tư, chi phí truyền tải và độ ổn định vận hành.

---

## 1.3. Bài toán nhận dạng và điều khiển bằng giọng nói

### 1.3.1. Thu nhận và xử lý tín hiệu âm thanh

Giọng nói là phương thức điều khiển tự nhiên và thuận tiện nhất trong nhà thông minh vì cho phép người dùng ra lệnh từ xa mà không cần thao tác tay trên công tắc hay điện thoại. Tuy nhiên, khác với điều kiện phòng thu tiêu chuẩn, tín hiệu thu từ micro gắn trên thiết bị gia dụng luôn chịu nhiều nguồn nhiễu phức tạp trong không gian sống như tiếng ồn ổn định từ quạt máy, điều hòa không khí, tiếng nói chuyện xung quanh, hiện tượng phản xạ dội âm qua tường phòng, các xung tiếng ồn va chạm đột ngột và thành phần dịch điện áp một chiều tần số rất thấp phát sinh từ đặc tính phần cứng mạch thu âm.

Để dòng tín hiệu âm thanh số thô đạt chất lượng sạch trước khi đi vào các khối suy luận hoặc gửi qua mạng, hệ thống xử lý âm thanh nhúng sử dụng chuỗi tiền xử lý tín hiệu âm thanh theo nguyên lý tổng quát minh họa ở Hình 1.9.

![Hình 1.9: Đường ống tiền xử lý tín hiệu âm thanh Audio Front-End](report_assets/reference_images/Hinh_1.6_ref_ESP_SR_AFE_Pipeline.png)

*Hình 1.9: Chuỗi xử lý tín hiệu âm thanh đầu vào qua các khâu triệt vọng, giảm nhiễu, tách tiếng nói và kích hoạt từ khóa (Nguồn: Espressif Systems).*

Tại ngõ vào phần cứng, âm thanh từ micro MEMS kỹ thuật số được truyền trực tiếp về vi điều khiển qua chuẩn giao tiếp nối tiếp âm thanh số I2S gồm đường xung nhịp bit, đường chọn kênh trái phải và đường dữ liệu như giản đồ định thời ở Hình 1.10. Chuẩn giao tiếp này loại bỏ bước chuyển đổi tương tự trên bo mạch nên giữ độ sạch tín hiệu cao và đồng bộ lấy mẫu ở tần số cố định, phổ biến ở mức 16 kHz cho tiếng nói.

![Hình 1.10: Giản đồ định thời đường truyền âm thanh số chuẩn I2S](report_assets/reference_images/Hinh_2.6_ref_I2S_Timing.png)

*Hình 1.10: Giản đồ định thời tín hiệu chuẩn giao tiếp âm thanh số I2S (Nguồn: Wikimedia Commons).*

Ngay sau khi lấy mẫu về bộ đệm nhớ, luồng âm thanh đi qua bộ lọc thông cao nhằm cắt bỏ thành phần dịch một chiều và tiếng ồn ù tần số cực thấp dưới dải tần cơ bản của giọng nói người. Kế tiếp, thuật toán giảm nhiễu kết hợp ước lượng mức nhiễu nền thích nghi giúp cập nhật liên tục ngưỡng ồn của căn phòng trong các khoảng yên lặng. Trọng tâm của khâu tiền xử lý là khối VAD, hoạt động bằng cách phân tích năng lượng và phân bố phổ trên từng khung ngắn khoảng 20 đến 30 ms để phân định lúc nào có tiếng người nói và lúc nào chỉ có im lặng hay tiếng ồn nền. Qua đó, hệ thống xác định chính xác điểm bắt đầu và kết thúc câu nói để chỉ đẩy dữ liệu thoại sạch lên mạng, đồng thời kết hợp bộ đệm giữ âm trước khi nói Pre-roll nhằm giữ lại đầy đủ các phụ âm đầu câu tránh bị cắt mất do độ trễ kích hoạt.

### 1.3.2. Nhận dạng từ khóa và khẩu lệnh

Bài toán nhận dạng từ khóa KWS trên vi điều khiển giải quyết mục tiêu phát hiện nhanh và chính xác sự xuất hiện của một số cụm từ mục tiêu ngắn trong luồng âm thanh liên tục. Khác với các hệ thống nhận dạng tiếng nói tổng quát cần bộ từ vựng hàng chục nghìn từ và tài nguyên máy chủ lớn, bài toán KWS chỉ làm việc trên tập từ vựng đóng cỡ nhỏ nhưng đòi hỏi độ trễ thấp, bộ nhớ gọn nhẹ và hoạt động ổn định trước tạp âm sinh hoạt cũng như sự đa dạng giọng nói.

Về nguyên lý, mô hình KWS áp dụng cơ chế cửa sổ trượt theo thời gian trên tín hiệu âm thanh liên tục như minh họa trong Hình 1.11. Một đoạn âm thanh có độ dài cố định thường quanh 1 giây được trượt tiến từng bước ngắn vài trăm mili giây; mỗi cửa sổ sau khi trích xuất đặc trưng sẽ đi qua mạng nơ-ron gọn nhẹ để tính xác suất rơi vào lớp từ khóa mục tiêu hay các lớp nền.

![Hình 1.11: Nguyên lý nhận dạng từ khóa đánh thức theo cửa sổ trượt](report_assets/reference_images/Hinh_1.6_ref_WakeNet_Workflow.png)

*Hình 1.11: Quy trình quét cửa sổ sóng âm, biến đổi phổ MFCC và phân loại từ khóa đánh thức (Nguồn: Espressif Systems).*

Thách thức thực tế lớn nhất của bài toán quét liên tục là cân bằng giữa tỷ lệ bỏ sót từ khóa khi người dùng nói nhỏ hoặc đứng xa với tỷ lệ kích hoạt nhầm khi trong phòng có người trò chuyện tự do hay phát các từ phát âm gần giống. Nếu gộp chung cả từ khóa đánh thức và nhiều khẩu lệnh điều khiển vào chung một mô hình chạy thường trực, ranh giới phân lớp bị chật chội và rất dễ kích hoạt nhầm giữa chừng hội thoại. Để khắc phục, giải pháp tiêu chuẩn tách bài toán thành hai tầng nối tiếp: tầng đầu tiên là mô hình phát hiện từ khóa đánh thức luôn lắng nghe có bổ sung lớp từ gần âm và lớp tiếng ồn sinh hoạt để chặn nhầm, còn tầng tiếp theo mới kích hoạt mô hình nhận dạng tập khẩu lệnh điều khiển trong một cửa sổ lắng nghe ngắn sau khi đã đánh thức thành công như quy trình ở Hình 1.12.

![Hình 1.12: Quy trình nhận dạng tập khẩu lệnh điều khiển tại chỗ](report_assets/reference_images/Hinh_1.6_ref_MultiNet_Workflow.png)

*Hình 1.12: Nguyên lý đối chiếu đặc trưng MFCC qua mô hình nhận dạng tập khẩu lệnh điều khiển cục bộ (Nguồn: Espressif Systems).*

### 1.3.3. Trích xuất đặc trưng âm học MFCC

Trong miền thời gian, tín hiệu sóng âm tiếng nói biến thiên nhanh với hàng chục nghìn mẫu số nguyên mỗi giây và phụ thuộc mạnh vào pha dao động tức thời, khiến việc đưa thẳng chuỗi mẫu thô vào mạng nơ-ron cỡ nhỏ trên vi điều khiển kém hiệu quả và dễ sai lệch theo đặc điểm micro hay nhiễu ngẫu nhiên. Vì vậy, trước khi đưa vào mô hình học sâu, tín hiệu âm thanh cần qua khâu trích xuất đặc trưng để chuyển từ dạng sóng một chiều dài sang biểu diễn gọn mang đúng đặc tính âm sắc và cấu trúc ngữ âm của giọng nói.

Phương pháp trích xuất hệ số MFCC là kỹ thuật chuẩn mực cho bài toán nhận dạng tiếng nói nhúng. Ý tưởng cốt lõi của MFCC bắt nguồn từ đặc tính thính giác của tai người: khả năng phân biệt cao độ của tai không biến đổi tuyến tính theo tần số vật lý Hertz mà phân giải mịn ở vùng tần số thấp dưới 1 kHz chứa nhiều năng lượng nguyên âm và thanh điệu, rồi giãn rộng dần ở vùng tần số cao. Từ nguyên lý quy đổi sang thang Mel đó, quy trình biến đổi một cửa sổ âm thanh số thành ma trận đặc trưng MFCC gồm năm công đoạn nối tiếp: nhấn trước tần số cao để cân bằng phổ năng lượng ở các phụ âm, chia khung ngắn chồng lấn từ 20 đến 30 ms kèm hàm cửa sổ trơn, biến đổi FFT sang phổ năng lượng, đưa qua ngân bộ lọc tam giác phân bố đều theo thang Mel để gom năng lượng từng dải tần, cuối cùng lấy logarit và biến đổi cosin rời rạc để thu gọn về ma trận hệ số đặc trưng hai chiều như minh họa ở Hình 1.13.

![Hình 1.13: Trích xuất đặc trưng MFCC và biểu diễn ma trận hệ số](report_assets/reference_images/Hinh_1.7_ref_EI_MFCC_Block.png)

*Hình 1.13: Minh họa dạng sóng đầu vào, bộ tham số cấu hình và ma trận hệ số đặc trưng MFCC (Nguồn: Edge Impulse).*

Tóm lại, chuỗi xử lý âm thanh tại biên gồm tiền xử lý giảm nhiễu và tách tiếng nói, nhận dạng từ khóa đánh thức theo cửa sổ trượt cùng rút trích đặc trưng MFCC đáp ứng tốt các khẩu lệnh cố định với tốc độ nhanh và không cần kết nối mạng. Đối với các câu nói tiếng Việt tự do nhiều biến thể diễn đạt, yêu cầu điều chỉnh tham số phần trăm hoặc hỏi đáp thông số môi trường ngoài tập khẩu lệnh đóng, luồng tiếng nói sạch sau tách câu được đẩy trực tiếp lên dịch vụ AI đám mây thông qua giao diện gọi hàm API đã phân tích ở mục 1.2.2 để suy luận ngữ nghĩa và phản hồi bằng giọng nói.

---

## 1.4. Giao thức truyền thông và nền tảng IoT Cloud

### 1.4.1. Giao thức truyền thông trong mạng Thread Mesh

Hoạt động trao đổi dữ liệu giữa thiết bị điều khiển trung tâm và các nút mạng trong nhà dựa trên bộ giao thức chuẩn của Thread Mesh. Tại hai tầng dưới cùng, chuẩn IEEE 802.15.4 quy định truyền dẫn vô tuyến băng tần 2.4 GHz theo cơ chế lắng nghe tránh xung đột với kích thước khung truyền tối đa 127 byte để tiết kiệm năng lượng phát cho nút cuối. Vì gói tin IPv6 chuẩn có phần tiêu đề lớn hơn nhiều khung vô tuyến ngắn này, lớp thích ứng 6LoWPAN thực hiện nén tiêu đề xuống vài byte và chia nhỏ gói tin khi cần thiết. Ở tầng vận chuyển và ứng dụng nội bộ, giao thức CoAP vận hành gọn nhẹ trên nền UDP với tiêu đề tối thiểu 4 byte, hỗ trợ cả gói tin có xác nhận cho lệnh điều khiển cần độ tin cậy lẫn gói tin không cần xác nhận cho bản tin kiểm tra kết nối định kỳ.

Tại rìa mạng, bộ định tuyến biên OTBR đóng vai trò cầu nối chuyển tiếp lưu lượng giữa mạng không dây Thread Mesh với mạng Wi-Fi hoặc Ethernet bên ngoài như minh họa ở Hình 1.14. Khi bộ xử lý chính tách rời chip thu phát vô tuyến chuyên dụng, giao thức nối tiếp Spinel qua đường UART đảm nhận chuyển tiếp khung dữ liệu và lệnh quản lý giữa hai vi điều khiển.

![Hình 1.14: Kiến trúc bộ định tuyến biên kết nối mạng Thread và Wi-Fi](report_assets/reference_images/Hinh_1.9_ref_OTBR_Architecture.png)

*Hình 1.14: Mô hình cầu nối của OpenThread Border Router giữa mạng Thread Mesh và mạng IP Wi-Fi (Nguồn: OpenThread).*

Đồng thời, mạng Thread tổ chức rõ ba phạm vi định địa chỉ IPv6 gồm địa chỉ nội liên kết, địa chỉ nội lưới phục vụ giao tiếp xuyên suốt đa chặng trong toàn vùng Thread và địa chỉ định tuyến toàn cục kết nối qua bộ định tuyến biên như thể hiện ở Hình 1.15. Với giao thức đăng ký dịch vụ đơn hướng SRP tích hợp tại bộ định tuyến biên, các nút mới gia nhập có thể tự công bố tên và địa chỉ IPv6 nội lưới lên hệ thống mà không phải phát quảng bá tràn mạng gây tốn băng thông.

![Hình 1.15: Phạm vi định địa chỉ IPv6 trong mạng Thread Mesh](report_assets/reference_images/Hinh_1.2_ref_OpenThread_Scopes.png)

*Hình 1.15: Phân tầng phạm vi định địa chỉ IPv6 nội liên kết, nội lưới và định tuyến toàn cục trong mạng Thread (Nguồn: OpenThread).*

### 1.4.2. Các giao thức truyền thông trên nền TCP/IP

Trên phân đoạn mạng Wi-Fi và đường truyền Internet kết nối thiết bị trung tâm với máy chủ bên ngoài, ba giao thức tầng ứng dụng phổ biến gồm HTTP/HTTPS, MQTT và WebSocket được sử dụng tùy theo đặc tính dữ liệu cần truyền.

HTTP và phiên bản bảo mật HTTPS làm việc theo mô hình hỏi đáp từng phiên độc lập trên nền TCP. Do tương thích sẵn với mọi trình duyệt web và công cụ lập trình, giao thức này thích hợp cho các thao tác rời rạc như cung cấp giao diện web cấu hình Wi-Fi ban đầu hoặc tải tệp dữ liệu thu âm, nhưng tốn chi phí mở lại kết nối nếu phải đồng bộ trạng thái liên tục.

MQTT vận hành theo mô hình xuất bản và đăng ký tin nhắn thông qua một máy chủ trung gian Broker như minh họa ở Hình 1.16. Với tiêu đề tối thiểu chỉ 2 byte, gói giữ kết nối nhẹ và tách biệt bên gửi với bên nhận theo từng chủ đề bản tin, MQTT rất phù hợp để đẩy dữ liệu cảm biến, cập nhật trạng thái thiết bị và nhận lệnh điều khiển từ xa trên nền tảng IoT Cloud.

![Hình 1.16: Mô hình xuất bản và đăng ký tin nhắn của giao thức MQTT](report_assets/reference_images/Hinh_1.11_ref_MQTT_PubSub.png)

*Hình 1.16: Nguyên lý xuất bản và đăng ký theo chủ đề thông qua Broker trong giao thức MQTT (Nguồn: Wikimedia Commons).*

WebSocket giữ một kết nối TCP duy nhất sau bước nâng cấp kết nối ban đầu để truyền nhận dữ liệu hai chiều đồng thời theo thời gian thực như thể hiện trong Hình 1.17. Vì loại bỏ được độ trễ bắt tay lặp lại giữa các gói tin, phiên bản bảo mật WebSocket TLS phù hợp cho việc truyền liên tục luồng âm thanh tiếng nói đi và nhận giọng nói trả về tức thời từ dịch vụ trí tuệ nhân tạo đám mây. Bảng 1.1 đối chiếu các tiêu chí chính của bốn giao thức sử dụng trong hai phân đoạn mạng.

![Hình 1.17: Cơ chế thiết lập kết nối và truyền nhận hai chiều WebSocket](report_assets/reference_images/Hinh_1.11_ref_WebSocket_Handshake.png)

*Hình 1.17: Quy trình nâng cấp kết nối HTTP Upgrade và duy trì kênh truyền hai chiều WebSocket (Nguồn: Wikimedia Commons).*

Bảng 1.1: Tổng hợp so sánh các giao thức truyền thông chính sử dụng trong hệ thống IoT.

| Tiêu chí so sánh | CoAP (trên Thread Mesh) | HTTP / HTTPS | MQTT | WebSocket (WSS) |
| :--- | :--- | :--- | :--- | :--- |
| Mô hình truyền thông | Yêu cầu / Đáp ứng | Yêu cầu / Đáp ứng | Xuất bản / Đăng ký qua Broker | Hai chiều đồng thời liên tục |
| Giao vận nền | UDP / 6LoWPAN (IPv6) | TCP / TLS | TCP / TLS | TCP / TLS |
| Độ lớn tiêu đề tối thiểu | 4 byte | Hàng trăm byte văn bản | 2 byte | 2 đến 14 byte |
| Phù hợp luồng liên tục | Thấp, tối ưu bản tin ngắn | Thấp, phải mở lại hoặc hỏi lặp | Trung bình, tối ưu tin trạng thái | Rất cao, truyền luồng thoại liên tục |
| Vai trò tiêu biểu | Điều khiển nút mạng nội bộ và đọc cảm biến | Cấu hình ban đầu và tải tệp dữ liệu | Đồng bộ dữ liệu và điều khiển qua IoT Cloud | Truyền nhận âm thanh thời gian thực với AI đám mây |

### 1.4.3. Nền tảng IoT Cloud ThingsBoard

ThingsBoard là nền tảng IoT mã nguồn mở hỗ trợ quản lý thiết bị kết nối, lưu trữ dữ liệu chuỗi thời gian, thiết lập chuỗi luật xử lý sự kiện và thiết kế bảng điều khiển trực quan trên trình duyệt web. Kiến trúc lõi của nền tảng gồm lớp truyền nhận giao thức, chuỗi luật xử lý, dịch vụ lõi và cơ sở dữ liệu lưu trữ như thể hiện trong Hình 1.18.

![Hình 1.18: Kiến trúc xử lý dữ liệu và chuỗi luật của nền tảng ThingsBoard](report_assets/reference_images/Hinh_1.10_ref_ThingsBoard_Architecture.png)

*Hình 1.18: Kiến trúc thành phần truyền tải, chuỗi luật và dịch vụ lưu trữ trên nền tảng ThingsBoard (Nguồn: ThingsBoard).*

Trên giao diện giao thức MQTT của ThingsBoard, luồng dữ liệu thiết bị được phân chia thành ba nhóm rõ ràng: dữ liệu đo lường chuỗi thời gian phục vụ lưu trữ và vẽ đồ thị biến thiên môi trường; thuộc tính thiết bị lưu thông số định danh hoặc cấu hình thiết bị; và cơ chế gọi thủ tục từ xa RPC cho phép người dùng bấm nút hoặc kéo thanh trượt trên giao diện web để gửi lệnh qua lớp vận chuyển xuống thiết bị và nhận xác nhận trạng thái ngược lại như minh họa trong Hình 1.19. Qua đó, ThingsBoard đóng vai trò giao diện giám sát và điều khiển từ xa đồng bộ với các thiết bị trong nhà.

![Hình 1.19: Luồng thực thi lệnh gọi thủ tục từ xa RPC trên ThingsBoard](report_assets/reference_images/Hinh_1.10_ref_ThingsBoard_RPC.png)

*Hình 1.19: Cơ chế truyền lệnh điều khiển từ xa RPC từ người dùng qua ThingsBoard tới thiết bị (Nguồn: ThingsBoard).*

---

## 1.5. Kết luận chương 1

Qua phân tích các cơ sở lý thuyết ở Chương 1, bài toán xây dựng hệ thống điều khiển nhà thông minh bằng giọng nói đặt ra yêu cầu kết hợp chặt chẽ giữa mạng lưới không dây IPv6 công suất thấp Thread Mesh với mô hình xử lý AI phân tầng biên và đám mây. Trong đó, suy luận tại biên giải quyết bài toán tốc độ và tính sẵn sàng ngoại tuyến thông qua trích xuất đặc trưng MFCC và mạng nơ-ron lượng tử hóa, còn dịch vụ AI đám mây thông qua giao diện gọi hàm API mở rộng khả năng hiểu ngữ nghĩa tiếng Việt tự nhiên. Cùng với sự phân vai hợp lý giữa CoAP, HTTP, MQTT, WebSocket và nền tảng ThingsBoard, các nguyên lý nền tảng này định hình trực tiếp các quyết định lựa chọn phần cứng, quy hoạch mạng và thiết kế phần mềm ở Chương 2.

---
# CHƯƠNG 2: THIẾT KẾ VÀ PHƯƠNG PHÁP TRIỂN KHAI HỆ THỐNG

Chương 2 phân tích các bài toán thiết kế kỹ thuật và cơ sở lựa chọn giải pháp cho toàn hệ thống, từ kiến trúc chức năng, phần cứng, mạng lưới Thread Mesh đến phần mềm đa nhân, hai mô hình AI tại biên và giao diện đồng bộ đám mây. Trọng tâm của chương là làm rõ lý do đánh đổi giữa các phương án thiết kế để bảo đảm độ ổn định, tốc độ phản hồi và khả năng mở rộng thực tế.

## 2.1. Kiến trúc tổng thể hệ thống

### 2.1.1. Phân tích yêu cầu và sơ đồ khối hệ thống

Để đáp ứng đồng thời tốc độ phản hồi nhanh trong sinh hoạt hàng ngày, khả năng đối thoại tiếng Việt tự nhiên và độ ổn định kết nối cho các thiết bị phân tán trong nhà, thiết kế hệ thống cần giải quyết bốn bài toán kỹ thuật cốt lõi. Trước hết, thiết bị trung tâm phải nhận dạng từ khóa đánh thức và xử lý các khẩu lệnh cơ bản ngay tại chỗ không cần Internet. Bên cạnh đó, hệ thống cần hiểu được câu nói tự nhiên đa dạng, điều chỉnh độ sáng theo tỷ lệ và tra cứu nhiệt độ, độ ẩm qua trí tuệ nhân tạo đám mây. Về truyền thông nội bộ, các thiết bị trong nhà phải liên kết theo mạng lưới không dây chuẩn IPv6 có khả năng tự tìm đường truyền thay thế và ghép nối an toàn. Cuối cùng, trạng thái toàn hệ thống phải luôn đồng bộ nhất quán giữa giọng nói, màn hình cảm ứng tại chỗ, nút nhấn vật lý và nền tảng IoT Cloud.

Từ các yêu cầu thiết kế trên, kiến trúc tổng thể ở mức chức năng của hệ thống được tổ chức theo mô hình ba khối liên kết như minh họa ở Hình 2.1.

![Hình 2.1: Sơ đồ khối kiến trúc tổng thể toàn hệ thống ở mức chức năng](report_assets/diagrams_png/Hinh_2.1_So_do_khoi_tong_the_he_thong.png)

*Hình 2.1: Sơ đồ khối kiến trúc tổng thể toàn hệ thống ở mức chức năng (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.1_So_do_khoi_tong_the_he_thong.drawio`).*

Trên Hình 2.1, thiết bị điều khiển trung tâm đóng vai trò cầu nối hợp nhất toàn hệ thống với bốn khối thành phần chính: khối thu phát âm thanh tiếp nhận giọng nói và phát phản hồi, khối hiển thị và điều khiển màn hình cảm ứng phục vụ thao tác tại chỗ, khối xử lý trung tâm đảm nhận suy luận AI tại biên và điều phối logic, cùng khối thu phát vô tuyến chuyên trách giao tiếp với mạng lưới thiết bị trong nhà. Phía bên trái, khối mạng Thread Mesh quy tụ ba thiết bị đầu cuối đại diện gồm công tắc, đèn điều chỉnh độ sáng và cảm biến nhiệt độ, độ ẩm. Phía bên phải, khối dịch vụ đám mây tách thành hai kênh kết nối song song trên nền Wi-Fi: dịch vụ AI Cloud Gemini Live API giao tiếp hai chiều qua WebSocket để xử lý hội thoại mở rộng và nền tảng IoT Cloud ThingsBoard đồng bộ dữ liệu, trạng thái qua MQTT.

### 2.1.2. Luồng hoạt động của hệ thống

Sự phối hợp xử lý giữa các khối chức năng ở mục 2.1.1 được tổ chức theo luồng điều khiển và trao đổi dữ liệu hai nhánh kết hợp điều phối trạng thái tập trung như Hình 2.2.

![Hình 2.2: Sơ đồ luồng hoạt động của toàn hệ thống](report_assets/diagrams_png/Hinh_2.2_Luong_hoat_dong_he_thong.png)

*Hình 2.2: Sơ đồ luồng hoạt động và trao đổi dữ liệu trong hệ thống (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.2_Luong_hoat_dong_he_thong.drawio`).*

Như Hình 2.2 cho thấy, dòng tín hiệu tiếng nói đi qua khối thu âm và tiền xử lý lọc tạp âm nền trước khi vào tầng nhận dạng tại biên. Nếu câu nói khớp từ khóa đánh thức và thuộc nhóm khẩu lệnh điều khiển cục bộ, luồng xử lý rẽ nhánh thẳng xuống bộ điều phối trạng thái trung tâm để gửi lệnh CoAP ra mạng Thread Mesh tức thì không qua Internet. Ngược lại, khi yêu cầu mang ngữ nghĩa tự do hoặc hỏi đáp thông số môi trường, luồng âm thanh sạch được chuyển lên dịch vụ AI Cloud để phân tích ý định, trả về yêu cầu gọi hàm điều khiển và phát âm thanh phản hồi. Ở chiều tương tác thủ công, mọi thao tác chạm màn hình cảm ứng tại chỗ hoặc bấm điều khiển trên web ThingsBoard cũng đi qua cùng một bộ điều phối trạng thái tập trung nhằm bảo đảm toàn bộ thiết bị thực thi, màn hình và nền tảng đám mây luôn phản ánh cùng một trạng thái duy nhất.

### 2.1.3. Kiến trúc mạng Thread Mesh

Mạng truyền thông không dây cục bộ được quy hoạch trên chuẩn mạng lưới IPv6 Thread vận hành ở băng tần 2.4 GHz (kênh 19, mã mạng cá nhân 0xa05e, tên mạng OpenThread-PTIT và tiền tố nội lưới fd00:0dad::/64) nhằm tách biệt lưu lượng điều khiển trong nhà khỏi mạng Wi-Fi gia đình. Cấu trúc liên kết logic giữa thiết bị trung tâm và ba nút mạng được thiết kế như Hình 2.3.

![Hình 2.3: Sơ đồ kiến trúc mạng Thread Mesh và vai trò các nút](report_assets/diagrams_png/Hinh_2.3_Kien_truc_mang_Thread_Mesh.png)

*Hình 2.3: Sơ đồ kiến trúc mạng Thread Mesh và phân bổ vai trò các nút thiết bị (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.3_Kien_truc_mang_Thread_Mesh.drawio`).*

Cấu trúc trên Hình 2.3 thể hiện thiết bị điều khiển trung tâm tích hợp bộ định tuyến biên đảm nhận đồng thời vai trò thiết bị dẫn đầu mạng, máy chủ đăng ký dịch vụ SRP và điểm tiếp nhận bản tin CoAP. Cả ba nút công tắc, đèn điều sáng và cảm biến đều thiết kế ở vai trò thiết bị FTD có khả năng định tuyến chuyển tiếp gói tin đa chặng ngang hàng giữa các nút khi bị ngăn cách bởi tường hoặc khoảng cách xa. Quy hoạch định danh dịch vụ SRP và tài nguyên giao tiếp CoAP của toàn mạng được đặc tả trong Bảng 2.1.

Bảng 2.1: Quy hoạch định danh dịch vụ SRP và tài nguyên CoAP trong mạng Thread Mesh.

| Nút thiết bị | Định danh SRP | Loại dịch vụ | Tài nguyên CoAP cung cấp | Luồng báo cáo về trung tâm |
| :--- | :--- | :--- | :--- | :--- |
| Thiết bị trung tâm | Bộ định tuyến biên | Máy chủ SRP | Tiếp nhận báo cáo trạng thái tại cổng 5683 | Nhận bản tin trạng thái và giám sát trực tuyến |
| Nút công tắc thông minh | relay-01 | Dịch vụ công tắc UDP | Đóng ngắt tải ON/OFF, đọc trạng thái, rời mạng | Gửi trạng thái ngay khi đổi và tin giám sát mỗi 30 giây |
| Nút đèn điều sáng | dimmer-01 | Dịch vụ đèn UDP | Điều chỉnh độ sáng 0 đến 100, đọc trạng thái, rời mạng | Gửi mức sáng khi đổi và tin giám sát mỗi 30 giây |
| Nút cảm biến môi trường | sensor-01 | Dịch vụ cảm biến UDP | Đọc nhiệt độ, độ ẩm hiện thời, rời mạng | Gửi dữ liệu mỗi 60 giây và tin giám sát mỗi 30 giây |

---

## 2.2. Giải pháp phần cứng và thiết kế mạng Thread Mesh

### 2.2.1. Thiết bị điều khiển trung tâm

Thiết bị điều khiển trung tâm phải xử lý đồng thời ba nhóm tải có đặc tính xung đột nhau: suy luận AI biên và xử lý âm thanh thời gian thực, kết nối Wi-Fi truyền nhận thoại song công với dịch vụ đám mây kèm hiển thị cảm ứng, và điều phối mạng lưới IEEE 802.15.4 trong cùng dải tần 2.4 GHz. Nếu tích hợp tất cả trên một chip thu phát vô tuyến duy nhất, quá trình chia sẻ ăng-ten theo thời gian giữa Wi-Fi và Thread gây trễ chuyển mạch và dễ làm giật luồng âm thanh liên tục. Vì vậy, phần cứng trung tâm được thiết kế theo kiến trúc hai vi điều khiển phối hợp: bộ xử lý chủ hiệu năng cao kết nối trực tiếp với một vi điều khiển xử lý vô tuyến độc lập qua đường truyền nối tiếp tốc độ cao.

Ở khối xử lý chính, hệ thống lựa chọn vi điều khiển ESP32-S3 phiên bản N16R8 tích hợp hai nhân Xtensa LX7 xung nhịp tối đa 240 MHz, bộ nhớ Flash 16 MB và bộ nhớ ngoài Octal PSRAM 8 MB giao tiếp tám đường dữ liệu như minh họa trên bo mạch Hình 2.4. Đặc điểm quan trọng của dòng chip này là trang bị tập lệnh vectơ SIMD 128 bit giúp tăng tốc đáng kể phép nhân tích lũy số nguyên 8 bit cho mạng nơ-ron nhúng, kết hợp bộ điều khiển DMA đa kênh cho âm thanh và màn hình cùng dung lượng Octal PSRAM đủ rộng để chứa các bộ đệm thoại và bộ nhớ đồ họa lớn mà SRAM nội không đáp ứng nổi.

![Hình 2.4: Bo mạch xử lý chính ESP32-S3 và các khối thành phần trên mạch](report_assets/reference_images/Hinh_2.4_ESP32_S3_Annotated.png)

*Hình 2.4: Bo mạch ESP32-S3-DevKitC-1 và chú thích các thành phần trên mạch (Nguồn: Espressif Systems).*

Ở khối thu phát vô tuyến mạng lưới, hệ thống sử dụng bo mạch ESP32-H2 như Hình 2.5 đóng vai trò vi điều khiển xử lý vô tuyến RCP. Vi điều khiển nhân RISC-V 96 MHz tích hợp phần cứng chuẩn IEEE 802.15.4 ở tầng vật lý và tầng liên kết dữ liệu, trao đổi khung dữ liệu Spinel với bộ xử lý chủ qua giao tiếp UART tốc độ 460800 bps. Thiết kế tách chip vô tuyến giúp sóng Wi-Fi và sóng Thread vận hành song song trên hai đường vô tuyến độc lập, vừa giảm xung đột băng tần 2.4 GHz vừa cô lập sự cố phần cứng nếu mạch vô tuyến gặp trục trặc.

![Hình 2.5: Bo mạch thu phát vô tuyến Thread ESP32-H2](report_assets/reference_images/Hinh_2.5_ESP32_H2_DevKit.jpg)

*Hình 2.5: Thực tế bo mạch phát triển ESP32-H2 tích hợp bộ thu phát vô tuyến IEEE 802.15.4.*

Với khối thu phát âm thanh tại chỗ, hệ thống từ bỏ giải pháp micro điện dung tương tự dùng bộ chuyển đổi ADC truyền thống do rất dễ nhiễm nhiễu nguồn số từ khối Wi-Fi và xung làm tươi màn hình. Ngõ vào sử dụng mô đun micro MEMS kỹ thuật số INMP441 minh họa ở Hình 2.6 tích hợp sẵn bộ điều biến Sigma-Delta bên trong xuất thẳng tín hiệu số 24 bit theo chuẩn I2S đạt tỷ số tín hiệu trên nhiễu 61 dBA, độ nhạy -26 dBFS và đáp tuyến phẳng từ 60 Hz đến 15 kHz. Chiều phát sử dụng mô đun khuếch đại số lớp D MAX98357A như Hình 2.7 nhận trực tiếp luồng PCM qua một kênh I2S độc lập kéo loa 4 Ohm công suất 3 W mà không cần đường xung nhịp chủ ngoài. Việc tách riêng hoàn toàn hai cổng I2S ở tần số 16 kHz cho chiều thu và 24 kHz cho chiều phát giúp thiết bị linh hoạt tạm tắt thu hoặc xả âm phản hồi mà không phải tái cấu hình bộ định thời âm thanh giữa phiên hội thoại.

![Hình 2.6: Mô đun micro MEMS kỹ thuật số INMP441](report_assets/reference_images/Hinh_2.6_INMP441_Clean.jpg)

*Hình 2.6: Mô đun micro MEMS kỹ thuật số INMP441 mặt trước và mặt sau chuẩn giao tiếp I2S.*

![Hình 2.7: Mô đun mạch khuếch đại âm thanh số lớp D MAX98357A](report_assets/reference_images/Hinh_2.7_MAX98357A_Module.jpg)

*Hình 2.7: Mô đun khuếch đại công suất âm thanh chuẩn I2S lớp D MAX98357A (Nguồn: Adafruit).*

Khối tương tác hiển thị tại chỗ sử dụng mô đun màn hình màu TFT 2.8 inch độ phân giải 320 nhân 240 điểm ảnh dùng bộ điều khiển ST7789V đi kèm tấm cảm ứng điện trở XPT2046 như Hình 2.8. Về thiết kế bus truyền thông, màn hình hiển thị đòi hỏi tốc độ xung cao 20 MHz kết hợp truyền thẳng DMA để đẩy hàng trăm kilobyte khung ảnh màu mỗi giây mà không làm tốn chu kỳ CPU, trong khi bộ điều khiển chạm lại làm việc ở tần số tối đa thấp khoảng 1 MHz kèm ngắt đánh thức. Nếu ghép chung hai linh kiện lên một bus SPI dùng chung, việc khóa chờ chuyển đổi tốc độ xung nhịp dễ gây giật khung hình hoặc làm nhiễu tọa độ chạm. Vì vậy, hệ thống tách màn hình và cảm ứng lên hai bus SPI độc lập, đi kèm điều biến PWM 5 kHz cho đèn nền và một nút nhấn vật lý kích hoạt nhanh trợ lý đám mây.

![Hình 2.8: Mô đun màn hình màu TFT 2.8 inch tích hợp cảm ứng XPT2046](report_assets/reference_images/Hinh_2.8_TFT_2_8_SPI_Clean.jpg)

*Hình 2.8: Mô đun màn hình màu TFT 2.8 inch giao tiếp SPI tích hợp tấm cảm ứng điện trở.*

### 2.2.2. Các nút mạng Thread Mesh

Ba nút thiết bị phân tán trong nhà được thiết kế xoay quanh hai dòng vi điều khiển nhân RISC-V tích hợp sẵn bộ thu phát vô tuyến IEEE 802.15.4 để thu gọn mạch điện, tiết kiệm điện năng và bảo đảm đủ tài nguyên vận hành ngăn xếp mạng lưới đầy đủ chức năng. Nút công tắc thông minh sử dụng ESP32-H2 kết nối với mô đun Relay 1 kênh có cách ly quang học như Hình 2.9 nhằm ngăn nhiễu xung điện áp ngược từ tải điện xoay chiều dội về khối vi điều khiển. Một chi tiết thiết kế quan trọng ở nút công tắc là cấu hình mạch kích hoạt mức thấp (mức 0 đóng tải, mức 1 ngắt tải): cách đấu nối này loại bỏ hiện tượng rơ-le tự đóng tải điện ngoài ý muốn trong khoảng thời gian ngắn khi vi điều khiển vừa cấp nguồn và các chân xuất tín hiệu còn ở trạng thái thả nổi ban đầu.

![Hình 2.9: Mô đun Relay 1 kênh cách ly quang học 5 V](report_assets/reference_images/Hinh_2.10_Relay_1CH_Module.jpg)

*Hình 2.9: Mô đun Relay 1 kênh dùng đóng ngắt tải điện (Nguồn: Components101).*

Hai nút còn lại gồm nút đèn điều sáng và nút cảm biến môi trường đều sử dụng vi điều khiển ESP32-C6 minh họa trên bo mạch Hình 2.10, tận dụng nhân xử lý RISC-V 160 MHz kết hợp bộ thu phát 802.15.4 và ngoại vi điều xung phần cứng. Trên nút đèn điều sáng, bộ tạo xung PWM được thiết kế ở tần số 5 kHz vượt xa ngưỡng nhạy cảm nhấp nháy của mắt người với độ phân giải 13 bit (dải giá trị 0 đến 8191), cho phép điều chỉnh mịn độ sáng đèn LED ngay cả ở vùng phần trăm thấp, đồng thời lưu bền vững mức sáng cuối vào NVS để tự động khôi phục đúng cường độ ánh sáng sau khi bật lại. Bên cạnh nút nhấn vật lý ghép nối trực tiếp, mạch còn thiết kế cơ chế ghép nối bằng chu kỳ đóng ngắt nguồn để người dùng thao tác ngay từ công tắc tường khi đèn lắp ở vị trí trên cao.

![Hình 2.10: Bo mạch vi điều khiển không dây ESP32-C6](report_assets/reference_images/Hinh_2.11_ESP32_C6_DevKit.jpg)

*Hình 2.10: Thực tế bo mạch phát triển ESP32-C6 tích hợp bộ thu phát vô tuyến IEEE 802.15.4.*

Nút cảm biến môi trường ghép nối ESP32-C6 với mô đun cảm biến nhiệt độ, độ ẩm số DHT11 như Hình 2.11 qua giao thức truyền nối tiếp một dây. Do đặc tính nhiệt ẩm trong phòng dân dụng biến thiên chậm, thiết kế lựa chọn chu kỳ lấy mẫu 60 giây một lần để giữ mức ổn định đo đạc của phần tử cảm biến điện trở và nhiệt điện trở bên trong, đồng thời áp đặt ngưỡng quá hạn dữ liệu 130 giây tại thiết bị trung tâm nhằm gắn cảnh báo nếu nút cảm biến mất kết nối quá hai chu kỳ đo. Các thành phần phần cứng vừa lựa chọn là nền tảng vật lý để tổ chức quy hoạch và quản trị mạng lưới không dây Thread Mesh trình bày ở mục 2.2.3.

![Hình 2.11: Mô đun cảm biến nhiệt độ và độ ẩm số DHT11](report_assets/reference_images/Hinh_2.12_DHT11_Sensor_Module.jpg)

*Hình 2.11: Mô đun cảm biến nhiệt độ, độ ẩm số DHT11 (Nguồn: Waveshare).*

### 2.2.3. Thiết kế mạng Thread Mesh

Một mạng lưới không dây trong đồ án tốt nghiệp không chỉ dừng ở việc truyền nhận gói tin cơ bản trong điều kiện lý tưởng, mà phải giải quyết đầy đủ các bài toán thực tế gồm tách xung đột vô tuyến tại bộ định tuyến biên, cố định quyền điều phối khi khởi động lại, duy trì ánh xạ địa chỉ IPv6 ổn định bất chấp biến động đường truyền, chống nhận nhầm trong quá trình ghép nối, phân loại độ tin cậy gói tin và phát hiện đúng thời điểm nút mất nguồn. Toàn bộ quy trình gia nhập, đăng ký và giám sát nút mạng được thiết kế theo lưu đồ Hình 2.12 và phân tích cụ thể qua năm cơ chế kỹ thuật dưới đây.

![Hình 2.12: Lưu đồ quy trình ghép nối, đăng ký dịch vụ và quản lý nút Thread Mesh](report_assets/diagrams_png/Hinh_2.13_Luu_do_ghep_noi_va_quan_ly_Thread.png)

*Hình 2.12: Lưu đồ quy trình ghép nối DTLS, đăng ký SRP và theo dõi trạng thái nút Thread Mesh (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.13_Luu_do_ghep_noi_va_quan_ly_Thread.drawio`).*

#### a) Kiến trúc tách Host–RCP
Tại thiết bị điều khiển trung tâm, ngăn xếp định tuyến biên OpenThread chạy trên bộ xử lý chủ ESP32-S3, còn lớp vật lý và lớp điều khiển truy cập môi trường chuẩn IEEE 802.15.4 nằm trên vi điều khiển vô tuyến ESP32-H2. Để hai vi điều khiển phối hợp như một bộ định tuyến biên hoàn chỉnh, dữ liệu khung vô tuyến và lệnh điều khiển được đóng gói theo giao thức Spinel (giao thức chuẩn của OpenThread chuyên dùng kết nối bộ xử lý chủ Host với mạch thu phát RCP) và truyền nhận qua cổng nối tiếp UART tốc độ 460800 bps. Trên ESP32-H2, toàn bộ dịch vụ tầng ứng dụng và nhật ký gỡ lỗi được tắt nhằm giảm trễ đóng gói và chuyển tiếp khung vô tuyến. Trong thực tế vận hành, nếu đường truyền nối tiếp bị lỏng dây hoặc chip vô tuyến chưa sẵn sàng lúc khởi động, cơ chế mặc định của OpenThread sẽ dừng hệ thống và đẩy thiết bị trung tâm vào vòng lặp khởi động lại liên tục. Để khắc phục điểm yếu này, thiết kế bổ sung cơ chế bắt lỗi mất phản hồi RCP để ghi nhận trạng thái vô tuyến ngoại tuyến, đóng an toàn luồng khởi tạo mạng Thread và chuyển thiết bị trung tâm sang chế độ hoạt động độc lập, giữ cho màn hình cảm ứng, nhận dạng giọng nói tại biên, AI đám mây và ThingsBoard vẫn tiếp tục vận hành bình thường.

#### b) Phân vai trò thiết bị
Mặc dù cả ba nút mạng sử dụng nguồn điện ổn định có thể cấu hình làm thiết bị đầu cuối đơn giản, hệ thống chủ động cấu hình toàn bộ ba nút hoạt động ở chế độ thiết bị Thread đầy đủ chức năng FTD. Cách chọn này giúp mọi nút đều có khả năng tự nâng cấp thành bộ định tuyến trung gian chuyển tiếp gói tin đa chặng khi đặt ở các phòng ngăn tường xa thiết bị trung tâm. Để cấu trúc mạng không bị xáo trộn quyền điều khiển sau các lần mất điện và có điện trở lại không đồng đều giữa các nút, trọng số dẫn đầu của bộ định tuyến biên trung tâm được cố định ở mức tối đa 255, trong khi cả ba nút mạng được đặt bằng 0. Sự chênh lệch này giúp thiết bị trung tâm luôn nắm giữ duy nhất vai trò thiết bị dẫn đầu điều phối chung toàn mạng và vận hành ổn định máy chủ đăng ký dịch vụ SRP.

#### c) Định địa chỉ IPv6 ổn định
Trong mạng Thread, mỗi nút sở hữu đồng thời địa chỉ định tuyến ngắn RLOC16 và địa chỉ định danh cố định ML-EID thuộc tiền tố nội lưới fd00:0dad::/64. Do địa chỉ RLOC16 thay đổi liên tục mỗi khi nút thay đổi nút cha trong cây định tuyến đa chặng, hệ thống không dùng RLOC16 để gửi lệnh điều khiển ứng dụng mà sử dụng địa chỉ ML-EID kết hợp máy chủ SRP ánh xạ tên dịch vụ logic của từng nút sang đúng địa chỉ IPv6 hiện thời. Nhằm giảm độ trễ tra cứu lặp đi lặp lại cũng như phòng ngừa trường hợp thiết bị trung tâm vừa khởi động lại trước khi nút kịp gửi lại đăng ký SRP, bộ quản lý danh mục thiết bị triển khai cơ chế phân giải địa chỉ theo ba tầng ưu tiên: ưu tiên lấy ngay địa chỉ nguồn IPv6 vừa thu được từ lưu lượng báo cáo thực tế còn mới trong vòng 45 giây qua; nếu quá hạn, tra cứu trực tiếp trong bảng SRP hiện thời và đồng bộ vào NVS; cuối cùng dự phòng bằng địa chỉ IPv6 lưu bền vững trong NVS cho tới khi nút hoàn tất cập nhật mới.

#### d) Ghép nối DTLS và phân loại bản tin
Quy trình ghép nối sử dụng giao thức mật mã DTLS dựa trên thuật toán trao đổi khóa xác thực mật khẩu EC-JPAKE trong một cửa sổ cấp phép kéo dài 60 giây trên bộ ủy quyền trung tâm với mã PIN thống nhất dùng chung nhằm giữ phiên bắt tay không bị đứt giữa chừng bởi bộ đếm đổi khóa. Khi đồng thời nhiều nút cũ đã đăng ký vẫn phát bản tin định kỳ mỗi 30 giây trong lúc cửa sổ ghép nối đang mở, hệ thống áp dụng bộ lọc loại trừ chặt chẽ mọi bản tin đến từ loại thiết bị đã tồn tại trong danh mục và đối chiếu độ tươi của bản ghi SRP sau khi phiên DTLS hoàn tất, tránh lỗi nhận nhầm một nút đang chạy sẵn thành nút mới vừa ghép nối. Đối với nút đèn điều sáng lắp tại vị trí khó bấm phím vật lý, hệ thống thiết kế bộ đếm chu kỳ đóng ngắt nguồn lưu trong NVS: nguồn phải duy trì ổn định ít nhất 1.5 giây để lọc nhiễu bật tắt công tắc chập chờn rồi mới ngắt trước mốc 5.0 giây lặp lại đủ 3 lần liên tiếp để đưa nút vào chế độ ghép nối. Trong truyền thông ứng dụng, hệ thống phân chia rõ ràng: các lệnh đóng ngắt rơ-le, chỉnh độ sáng và bản tin công bố gia nhập sử dụng gói CoAP có xác nhận để bảo đảm tin cậy qua cơ chế báo nhận và tái truyền tự động của lớp truyền tải, còn các bản tin giám sát định kỳ mỗi 30 giây dùng gói CoAP không cần xác nhận nhằm tránh cộng dồn lưu lượng gói ACK gây nghẽn mạng.

#### e) Giám sát trực tuyến và thu hồi nút đã xóa
Một nhược điểm lớn khi dựa vào trạng thái bản ghi trên máy chủ SRP để đánh giá kết nối là máy chủ SRP vẫn lưu giữ bản ghi thiết bị trong suốt thời gian thuê kéo dài sau khi nút đột ngột mất nguồn điện, dẫn tới giao diện báo trực tuyến giả trong thời gian dài. Do vậy, hệ thống tách biệt hoàn toàn cơ chế giám sát hiện diện dựa trên dấu thời gian bản tin báo cáo định kỳ thực tế thu nhận tại cổng CoAP trung tâm, ấn định ngưỡng quá hạn 75 giây (tương ứng 2.5 chu kỳ gửi 30 giây) để xác nhận nút ngoại tuyến. Ngoài ra, để xử lý nút bị xóa quay lại mạng khi người dùng đã gỡ bỏ nó lúc mất điện, ngay thời điểm nút đó được cấp nguồn trở lại và gửi bản tin công bố cấu hình cũ về trung tâm, bộ điều phối lập tức đối chiếu danh mục quản lý hiện hành và gửi lệnh buộc rời mạng yêu cầu nút xóa bỏ bộ thông số mạng Thread lưu cục bộ để chấm dứt xung đột.

---

## 2.3. Phần mềm và phân tích kỹ thuật thiết kế

### 2.3.1. Kiến trúc phần mềm phân lớp và cơ chế đồng bộ

Để hệ thống đa vi điều khiển giữ được tính mô đun rõ ràng, dễ bảo trì khi thay đổi phần cứng hoặc bổ sung tính năng AI và giao diện, phần mềm toàn hệ thống được thiết kế theo mô hình phân lớp tách biệt rõ giữa tầng trình điều khiển phần cứng, tầng giao thức mạng, tầng điều phối xử lý AI và tầng ứng dụng như minh họa trên sơ đồ Hình 2.13.

![Hình 2.13: Sơ đồ kiến trúc phần mềm phân lớp của toàn hệ thống](report_assets/diagrams_png/Hinh_2.14_Kien_truc_phan_mem_he_thong.png)

*Hình 2.13: Kiến trúc phần mềm phân lớp trên thiết bị trung tâm, mạch vô tuyến và các nút mạng (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.14_Kien_truc_phan_mem_he_thong.drawio`).*

Cấu trúc trên Hình 2.13 chia phần mềm thiết bị trung tâm ESP32-S3 thành bốn tầng chồng lên nhau, mỗi tầng chỉ trao đổi dữ liệu với tầng kề cận thông qua giao diện hàm trừu tượng. Tầng trình điều khiển phần cứng dưới cùng quản lý giao tiếp thu phát âm thanh số I2S, hai kênh SPI riêng biệt cho màn hình và cảm ứng cùng đường nối tiếp UART đóng vai trò kênh truyền vật lý giao tiếp với mạch vô tuyến. Tầng giao thức mạng bên trên đảm nhận ngăn xếp Wi-Fi (kèm cấu hình ban đầu qua SoftAP và đồng bộ giờ SNTP), ngăn xếp định tuyến biên OpenThread, ủy quyền ghép nối, máy chủ SRP và trình khách CoAP; tại đây các bản tin điều khiển vô tuyến được đóng gói theo giao thức Spinel rồi truyền qua cổng UART tốc độ 460800 bps xuống mạch ESP32-H2 thực thi truyền phát IEEE 802.15.4. Tầng điều phối và xử lý AI ở tầng giữa chứa bộ điều phối trạng thái tập trung, máy trạng thái giọng nói tại biên và luồng giao tiếp WebSocket với Gemini Live. Trên cùng là tầng ứng dụng và giao diện vận hành năm màn hình đồ họa cảm ứng LVGL cùng trình khách MQTT trao đổi dữ liệu với ThingsBoard Cloud. Trong khi đó, mạch vô tuyến RCP chỉ chạy tối giản hai khối giải mã giao thức Spinel trên UART và lớp MAC/PHY 802.15.4, còn các nút mạng tổ chức ba tầng với khóa đồng bộ Mutex bảo vệ các biến trạng thái tải, PWM và nhiệt ẩm trước truy cập song song giữa tác vụ đọc cảm biến hoặc phím nhấn với luồng phản hồi vô tuyến.

Tại tầng điều phối và xử lý AI của thiết bị trung tâm, yêu cầu kỹ thuật quan trọng nhất là giữ nhất quán dữ liệu khi cùng lúc tồn tại bốn nguồn điều khiển gồm giọng nói tại biên, AI đám mây, màn hình cảm ứng và giao diện web từ xa. Thiết kế áp dụng một bản ghi trạng thái duy nhất trong bộ nhớ khóa bằng Mutex: mọi yêu cầu thay đổi trạng thái đều phải cập nhật bản ghi gốc trước khi phát lệnh CoAP, vẽ lại màn hình và gửi bản tin lên ThingsBoard, tránh sai lệch thứ tự khi các kênh phản hồi lệch nhịp như phân tích chi tiết ở mục 2.5.4. Ngoài ra, bộ quản lý Wi-Fi kiểm tra trạng thái bận của luồng xử lý giọng nói để tạm hoãn chu kỳ quét kết nối lại Wi-Fi trong lúc người dùng đang thu âm ra lệnh tại chỗ, tránh làm rớt mẫu hoặc gây nhiễu lên đường thu âm thanh.

### 2.3.2. Lập lịch đa nhân thời gian thực và kiến trúc bộ nhớ

Khi triển khai thực tế trên vi điều khiển hai nhân ESP32-S3 với dung lượng bộ nhớ nội giới hạn nhưng phải xử lý đồng thời đồ họa màu, mã hóa kết nối TLS, ngăn xếp mạng Wi-Fi/Thread và tín hiệu âm thanh liên tục, thiết kế lập lịch tác vụ và phân bổ bộ nhớ quyết định trực tiếp độ ổn định của toàn thiết bị. Kiến trúc phân bổ đa nhân và phân tầng bộ nhớ được thiết kế theo sơ đồ Hình 2.14.

![Hình 2.14: Sơ đồ phân bổ tác vụ đa nhân và phân tầng bộ nhớ](report_assets/diagrams_png/Hinh_2.15_Quan_ly_tac_vu_da_nhan_va_bo_nho.png)

*Hình 2.14: Sơ đồ phân bổ tác vụ đa nhân và phân tầng SRAM/PSRAM trên thiết bị trung tâm (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.15_Quan_ly_tac_vu_da_nhan_va_bo_nho.drawio`).*

#### a) Phân tách tải đa nhân giữa xử lý mạng bất đồng bộ và âm thanh thời gian thực
Các tác vụ truyền thông mạng như ngăn xếp Wi-Fi, TCP/IP, bắt tay mã hóa WebSocket TLS, OpenThread và vẽ đồ họa màn hình LVGL có thời gian chiếm dụng CPU biến động mạnh theo tình trạng mạng và thao tác chạm. Nếu chạy chung nhân với vòng thu âm và phát âm thanh số, các chu kỳ chờ mạng hoặc vẽ khung hình sẽ làm trễ lịch đọc bộ đệm DMA, dẫn tới mất mẫu âm thanh đầu vào, sai lệch ma trận đặc trưng nhận dạng giọng nói và đứt tiếng phát ra loa. Vì vậy, thiết kế trên Hình 2.14 ghim cố định toàn bộ tác vụ mạng và giao diện về nhân xử lý giao thức (Core 0), nhường trọn nhân xử lý ứng dụng (Core 1) với nhịp hệ thống thời gian thực 1000 Hz cho đường ống âm thanh và suy luận AI biên.

Trên nhân xử lý âm thanh Core 1, thứ tự ưu tiên được phân cấp chặt chẽ theo độ nhạy với trễ phần cứng: luồng phát âm thanh ra loa giữ mức ưu tiên cao nhất (mức 8) để bảo đảm không bị ngắt nhịp, kế đến là tác vụ giải mã âm thanh và JSON (mức 7), tiếp theo là tác vụ thu âm kèm lọc thông cao, tách tiếng nói và chạy mô hình từ khóa đánh thức (mức 6), gửi luồng thoại cùng nút nhấn vật lý (mức 5), còn tác vụ suy luận khẩu lệnh nặng hơn được tách sang luồng bất đồng bộ (mức 4) nhằm không chặn vòng lấy mẫu DMA liên tục. Đồng thời, thiết kế tách hoàn toàn bước lắp khung gói tin WebSocket trên Core 0 khỏi bước phân tích chuỗi JSON và gọi lệnh điều khiển CoAP trên Core 1 thông qua hàng đợi bản tin trung gian, vì vậy thời gian chờ phản hồi từ nút Thread không làm treo luồng đọc gói tin từ máy chủ đám mây.

#### b) Bộ nhớ hai tầng và khởi tạo an toàn
Trong phần cứng vi điều khiển trung tâm, SRAM nội tốc độ cao có dung lượng hạn chế nhưng là vùng nhớ duy nhất cho phép bộ điều khiển DMA phần cứng truy cập trực tiếp và giữ an toàn khi bộ nhớ Flash bị tạm khóa bộ đệm trong lúc ghi cấu hình. Ngược lại, Octal PSRAM ngoài có dung lượng lớn 8 MB thích hợp chứa các vùng đệm dữ liệu lớn nhưng không dùng làm bộ đệm DMA trực tiếp. Từ đặc tính đó, hệ thống phân chia rõ ràng bộ nhớ thành hai tầng như Hình 2.14: toàn bộ bộ đệm vòng phát loa 1 MB, hàng đợi bản tin JSON 768 KB, bộ đệm gửi thoại 256 KB, bộ đệm ghép khung WebSocket 256 KB, vùng giải mã PCM 192 KB, đệm mẫu khẩu lệnh 48 KB và vùng cấp phát của giao diện LVGL, phân tích JSON đều được ép cấp phát lên PSRAM ngoài. Trong khi đó, SRAM nội chỉ giữ lại các bộ đệm phần cứng tối cần thiết gồm đệm DMA thu phát âm thanh được tinh gọn kích thước từng khung (giữ 6 bộ mô tả 240 khung mẫu thay vì kích thước mặc định tốn kém, tiết kiệm hơn 42 KB SRAM nội liền khối), đệm DMA truyền ảnh màn hình và mức tối thiểu 48 KB dự phòng cố định cho hệ thống.

Để kiến trúc bộ nhớ vận hành ổn định dài hạn mà không gặp lỗi cấp phát thất bại hoặc treo hệ thống, thiết kế áp dụng hai nguyên tắc phối hợp chặt chẽ. Trước tiên, trình tự khởi tạo phần cứng được cố định ưu tiên cấp phát cho khối âm thanh DMA rồi tới màn hình cảm ứng ngay khi vùng SRAM nội liền khối còn nguyên vẹn trước khi mở kết nối Wi-Fi, mạng Thread và các dịch vụ đám mây. Bên cạnh đó, nhằm bảo vệ an toàn khi ghi bộ nhớ bền vững NVS từ các tác vụ đặt ngăn xếp trên PSRAM ngoài, mọi thao tác lưu danh sách nút, mức sáng hoặc địa chỉ IPv6 đều kiểm tra vị trí con trỏ ngăn xếp; nếu ngăn xếp đang nằm trên PSRAM, lệnh ghi được ủy quyền chuyển tiếp sang tác vụ bộ định thời có ngăn xếp đặt trong SRAM nội, tránh xung đột truy cập mỗi khi bộ nhớ đệm Flash tạm dừng phục vụ ghi.

### 2.3.3. Tiêu chí lựa chọn công cụ phát triển, huấn luyện AI và xử lý dữ liệu

Việc phát triển đồng bộ cho ba dòng vi điều khiển thuộc hai kiến trúc tập lệnh khác nhau (Xtensa LX7 trên thiết bị trung tâm và RISC-V 32 bit trên mạch vô tuyến và các nút mạng), kết hợp huấn luyện mô hình học sâu nhúng và xử lý dữ liệu âm thanh đặt ra yêu cầu cao về tính đồng nhất và khả năng tối ưu tài nguyên. Toàn bộ nền tảng, thư viện và công cụ được lựa chọn dựa trên phân tích kỹ thuật theo bốn nhóm dưới đây.

#### a) Nền tảng lập trình nhúng
Thay vì sử dụng các khung lập trình rút gọn che giấu cấu hình cấp thấp, hệ thống lựa chọn bộ công cụ phát triển chính thức ESP-IDF phiên bản 5.4.3 trên Visual Studio Code kết hợp hệ thống biên dịch CMake và Ninja như minh họa giao diện làm việc ở Hình 2.15. Tiêu chí lựa chọn nằm ở khả năng biên dịch chéo thống nhất cho cả hai kiến trúc Xtensa và RISC-V từ một cấu trúc thành phần chuẩn, đi kèm công cụ esptool nạp firmware và kiểm soát chính xác kích thước bộ đệm DMA, cấu hình phân bổ bộ nhớ PSRAM và bảng phân vùng lưu trữ mà khung trung gian thông thường không can thiệp sâu được. Bên trong ESP-IDF, hệ điều hành thời gian thực FreeRTOS được cấu hình nhịp ngắt hệ thống ở mức 1000 Hz (tương ứng mỗi lát thời gian lập lịch dài 1 ms thay vì mức mặc định 10 ms), nhờ vậy các vòng chờ thu phát âm thanh qua I2S DMA, đọc phím và truyền nhận mạng đạt độ chính xác điều phối ở mức 1 ms thông qua cơ chế ghim tác vụ theo nhân CPU, hàng đợi bản tin và khóa đồng bộ Mutex.

![Hình 2.15: Giao diện lập trình tích hợp Visual Studio Code kết hợp tiện ích mở rộng ESP-IDF](report_assets/reference_images/Hinh_2.15_VSCode_ESP_IDF.png)

*Hình 2.15: Môi trường phát triển tích hợp Visual Studio Code với tiện ích mở rộng Espressif ESP-IDF v5.4.3 phục vụ biên dịch và nạp firmware cho các dòng chip ESP32.*

#### b) Ngăn xếp truyền thông và bảo mật đa tầng
Thay vì tự xây dựng các trình phân tích gói tin thủ công dễ phát sinh lỗi an toàn bộ nhớ, đồ án khai thác trực tiếp các thành phần chuẩn đã kiểm chứng của ESP-IDF gồm ngăn xếp OpenThread (hỗ trợ đầy đủ bộ định tuyến biên, ủy quyền ghép nối, máy chủ và máy khách SRP, CoAP cùng giao thức Spinel trên UART), ngăn xếp mạng kép lwIP, thư viện mật mã mbedTLS cho kênh TLS/WSS và DTLS, phân giải tên cục bộ mDNS cùng bộ thành phần WebSocket hai chiều, MQTT và máy chủ web HTTP cho cấu hình Wi-Fi ban đầu. Các thành phần này hỗ trợ trực tiếp cấu hình ép cấp phát bộ đệm mạng lên PSRAM để tiết kiệm tối đa RAM nội.

#### c) Nền tảng huấn luyện AI biên Edge Impulse
Đối với bài toán học máy chạy trên vi điều khiển, Edge Impulse Studio được chọn làm công cụ thiết kế và huấn luyện mô hình tại biên theo luồng khối trực quan minh họa ở Hình 2.16. Nền tảng cung cấp quy trình khép kín từ kiểm tra phân bố mẫu theo từng nhãn dữ liệu, thiết lập khối trích xuất đặc trưng MFCC với cửa sổ trượt và bước nhảy xác định, xây dựng và huấn luyện mạng nơ-ron tích chập, đánh giá bằng ma trận nhầm lẫn trên tập kiểm thử độc lập tới bước lượng tử hóa toàn phần trọng số sang số nguyên 8 bit INT8. Điểm quyết định khi triển khai xuống phần cứng nhúng nằm ở trình biên dịch EON Compiler của Edge Impulse: thay vì nhúng trình thông dịch TensorFlow Lite Micro tốn bộ nhớ cho biểu đồ mạng lúc chạy, EON Compiler biên dịch thẳng kiến trúc mô hình thành mã nguồn C++ tĩnh tối ưu kết hợp bộ nhân tăng tốc ESP-NN tận dụng tập lệnh vectơ SIMD trên ESP32-S3, cắt giảm đáng kể RAM đỉnh và thời gian suy luận thực tế.

![Hình 2.16: Quy trình thiết kế khối trích xuất đặc trưng và huấn luyện mạng phân loại trên Edge Impulse Studio](report_assets/reference_images/Hinh_1.7_ref_EI_Create_Impulse.png)

*Hình 2.16: Giao diện thiết kế chuỗi khối xử lý cửa sổ âm thanh, trích xuất đặc trưng MFCC và bộ phân loại mạng nơ-ron trên Edge Impulse Studio (Nguồn: Edge Impulse).*

#### d) Công cụ thu thập dữ liệu, xử lý âm thanh và giao diện
Thực tế triển khai cho thấy mô hình KWS huấn luyện hoàn toàn từ giọng ghi trên điện thoại hoặc máy tính thường giảm độ chính xác khi chạy trên thiết bị thật do khác biệt đáp tuyến tần số và mức khuếch đại của micro MEMS. Để giải quyết vấn đề này kết hợp xử lý tín hiệu sạch trước khi nhận dạng, đồ án xây dựng chuỗi công cụ thu thập, chuẩn hóa dữ liệu và tiền xử lý âm thanh theo sơ đồ Hình 2.17: một chế độ firmware thu mẫu riêng chạy trực tiếp trên thiết bị trung tâm sử dụng micro INMP441, kết nối với máy chủ web HTTP qua Wi-Fi và tập lệnh Python tự động tải, gán nhãn từng mẫu WAV 16 kHz đơn kênh 16 bit về máy tính; song song đó, công cụ Python kết hợp FFmpeg và thư viện pydub chuyển đổi hàng loạt bản thu ngoài từ nhiều giọng nói nam nữ về cùng định dạng chuẩn WAV 16 kHz đơn kênh trước khi đưa lên Edge Impulse Studio. Ở khâu tiền xử lý âm thanh khi vận hành thực tế trên thiết bị, hệ thống sử dụng bộ thư viện xử lý tiếng nói ESP-SR tích hợp bộ lọc thông cao và khối tách tiếng nói WebRTC VAD hoạt động ổn định trước tạp âm nền. Ngoài ra, lớp giao diện tại chỗ sử dụng thư viện đồ họa LVGL hỗ trợ phông chữ tiếng Việt có dấu kết hợp truyền đệm kép DMA, cùng thư viện đọc cảm biến chuẩn giao tiếp nối tiếp một dây cho DHT11 và cJSON cho phân tích bản tin trên PSRAM.

![Hình 2.17: Sơ đồ quy trình công cụ thu thập, chuyển đổi và tiền xử lý dữ liệu âm thanh](report_assets/diagrams_png/Hinh_2.25_Cong_cu_thu_thap_va_xu_ly_am_thanh.png)

*Hình 2.17: Chuỗi công cụ thu mẫu qua micro trên mạch, chuẩn hóa bản thu bằng Python/FFmpeg và tiền xử lý ESP-SR (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.25_Cong_cu_thu_thap_va_xu_ly_am_thanh.drawio`).*

---

## 2.4. Đề xuất mô hình học máy nhận dạng từ khóa

### 2.4.1. Mô hình từ khóa đánh thức và mô hình khẩu lệnh

Trong môi trường gia đình có nhiều hội thoại tự nhiên, việc gộp chung cả từ khóa đánh thức và các khẩu lệnh điều khiển vào một mô hình quét liên tục làm ranh giới giữa các lớp trở nên chật chội, dễ gây kích hoạt nhầm giữa chừng câu nói bình thường. Để giải quyết hiệu quả bài toán này, hệ thống đề xuất kiến trúc hai mô hình học máy chạy nối tiếp nhau tại biên như Hình 2.18.

![Hình 2.18: Sơ đồ kiến trúc hai mô hình nhận dạng từ khóa và khẩu lệnh nối tiếp tại biên](report_assets/diagrams_png/Hinh_2.16_Kien_truc_hai_mo_hinh_AI_bien.png)

*Hình 2.18: Kiến trúc hai mô hình nhận dạng từ khóa đánh thức và khẩu lệnh chạy nối tiếp tại biên (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.16_Kien_truc_hai_mo_hinh_AI_bien.drawio`).*

Trên Hình 2.18, Mô hình 1 luôn quét trượt liên tục trên luồng âm thanh 16 kHz ở cửa sổ độ dài 1.0 giây với bước nhảy 250 ms (tương ứng 4 lần suy luận mỗi giây) để tìm cụm từ đánh thức "Hey Cherry". Điểm thiết kế quan trọng của Mô hình 1 là bổ sung riêng một lớp chặn nhầm gồm các từ và cụm âm phát âm gần giống với từ khóa mục tiêu bên cạnh lớp nhiễu nền và tiếng nói khác. Chỉ khi Mô hình 1 xác nhận vượt ngưỡng tin cậy, hệ thống mới kích hoạt Mô hình 2 đánh giá theo lượt trên cửa sổ 1.2 giây để phân loại bốn khẩu lệnh điều khiển cục bộ (bật đèn, tắt đèn, bật công tắc, tắt công tắc) hoặc nhận diện thuộc hai lớp loại trừ (nhiễu nền, câu khác) nhằm định tuyến sang AI Cloud khi có mạng Internet.

### 2.4.2. Trích xuất đặc trưng MFCC và mạng CNN

Từ quy trình huấn luyện trên Edge Impulse Studio đã trình bày ở mục 2.3.3, hai mô hình tại biên chuyển hóa tín hiệu âm thanh thành ma trận đặc trưng MFCC trước khi đi qua mạng nơ-ron tích chập một chiều lượng tử hóa INT8 theo cấu trúc các khối chi tiết ở Hình 2.19.

![Hình 2.19: Sơ đồ khối trích xuất đặc trưng MFCC và mạng CNN lượng tử hóa INT8](report_assets/diagrams_png/Hinh_2.17_Trich_xuat_MFCC_va_mang_CNN_INT8.png)

*Hình 2.19: Chuỗi khối trích xuất đặc trưng MFCC và kiến trúc mạng CNN lượng tử hóa INT8 (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.17_Trich_xuat_MFCC_va_mang_CNN_INT8.drawio`).*

Trên kiến trúc Hình 2.19, khối trích xuất MFCC sử dụng 16 hệ số cepstral trên 32 bộ lọc Mel với kích thước FFT 256 điểm, khung 20 ms dịch bước 15 ms, hệ số nhấn trước 0.98 và lọc cắt thấp 80 Hz nhằm loại tạp âm nền tần số thấp ngay ở khâu đặc trưng. Tiếp nối là ba tầng tích chập một chiều với tầng đầu 16 bộ lọc nhân kích thước 5 và hai tầng kế tiếp 32 rồi 64 bộ lọc nhân kích thước 3 xen kẽ các lớp gộp giảm chiều MaxPooling cùng lớp Dropout 0.25 để trích rút đặc trưng ngữ âm bất biến nhẹ theo thời gian và hạn chế học vẹt. Kết thúc mạng là tầng Flatten, tầng phân loại Dense với hàm Softmax ở đầu ra, được lượng tử hóa INT8 và biên dịch tĩnh qua EON Compiler giữ vùng nhớ suy luận Tensor Arena dưới 5 KB cho mỗi mô hình. Bảng 2.2 tổng hợp đầy đủ các tham số thiết kế của hai mô hình.

Bảng 2.2: Tham số thiết kế khối trích xuất MFCC và kiến trúc mạng CNN của hai mô hình tại biên.

| Tham số thiết kế | Mô hình 1: Từ khóa đánh thức | Mô hình 2: Khẩu lệnh điều khiển |
| :--- | :--- | :--- |
| Dự án trên Edge Impulse | Dự án 1142431 | Dự án 1147290 |
| Độ dài cửa sổ đầu vào | 1.0 giây (16000 mẫu @ 16 kHz) | 1.2 giây (19200 mẫu @ 16 kHz) |
| Chế độ phân tích | Trượt liên tục mỗi 250 ms (4 lần/giây) | Đánh giá theo lượt (dịch tâm ±2000 mẫu) |
| Cấu hình đặc trưng MFCC | 16 hệ số, 32 bộ lọc Mel, FFT 256, khung 20 ms/15 ms, cắt thấp 80 Hz | 16 hệ số, 32 bộ lọc Mel, FFT 256, khung 20 ms/15 ms, cắt thấp 80 Hz |
| Kích thước véc-tơ đặc trưng | 1056 phần tử (66 khung nhân 16 hệ số) | 1264 phần tử (79 khung nhân 16 hệ số) |
| Kiến trúc mạng CNN | Ba tầng Conv1D (16 nhân 5, 32 nhân 3, 64 nhân 3) + MaxPooling + Dropout 0.25 -> Flatten 576 -> Output 4 lớp | Ba tầng Conv1D (16 nhân 5, 32 nhân 3, 64 nhân 3) + MaxPooling + Dropout 0.25 -> Flatten 640 -> Output 6 lớp |
| Các lớp đầu ra | 4 lớp: từ khóa "Hey Cherry", nhiễu nền, từ gần âm, câu khác | 6 lớp: bật công tắc, bật đèn, tắt công tắc, tắt đèn, nhiễu nền, câu khác |
| Vùng nhớ Tensor Arena (INT8) | 4496 byte (xấp xỉ 4.39 KB) | 4880 byte (xấp xỉ 4.77 KB) |

### 2.4.3. Tổ chức tập dữ liệu và chuẩn hóa tín hiệu

Để hai mô hình biên vừa khớp dải đáp tuyến phần cứng micro trên thiết bị vừa khái quát hóa tốt cho nhiều giọng nam nữ ở các khoảng cách khác nhau, tập dữ liệu thu thập và chuẩn hóa từ mục 2.3.3 được tách theo tỷ lệ 80 phần trăm cho huấn luyện và 20 phần trăm cho kiểm định đánh giá mô hình, kết hợp tăng cường dữ liệu bằng tạp âm phòng sinh hoạt và dịch nhẹ thời gian để tăng độ bền trước nhiễu. Cơ cấu lớp được thiết kế cân bằng giữa mẫu giọng mục tiêu, nhiễu phòng thực tế (tiếng quạt, gõ bàn, hội thoại xa), các câu nói ngẫu nhiên và riêng tập từ phát âm gần giống nhằm đẩy ranh giới phân loại tránh lệch về lớp kích hoạt.

Khi triển khai suy luận trên thiết bị, tín hiệu đầu vào của hai mô hình cần giải quyết hai bài toán chuẩn hóa khác nhau. Với Mô hình 1 quét trượt liên tục, việc lấy đỉnh biên độ tức thời dễ bị méo bởi xung va chạm đột ngột làm tụt sai hệ số khuếch đại; do đó bộ chuẩn hóa sử dụng giá trị trung vị 3 điểm trên các khung quét gần nhất kết hợp ngưỡng năng lượng tối thiểu để chỉ khuếch đại tiếng nói thực sự. Ngoài ra, cơ chế quyết định tích hợp bộ lọc khóa chặn nhầm khi lớp từ gần âm chiếm ưu thế và hỗ trợ xác nhận theo cả mức đỉnh đơn khung lẫn tính ổn định qua hai khung liên tiếp.

Với Mô hình 2 đánh giá khẩu lệnh theo từng lượt sau tiếng chuông báo, biên độ được chuẩn hóa theo ngưỡng phân vị nhằm loại bỏ ảnh hưởng của tiếng nổ gió ở đầu hoặc cuối câu nói, đồng thời đưa phần lời nói về chính giữa khung 1.2 giây để suy luận đồng thời ở vị trí tâm và hai vị trí dịch chuyển nhằm bù sai lệch căn thời gian. Đặc biệt, phần khoảng trống hai đầu khung được đệm bằng chính đoạn nhiễu nền êm nhất đo được trong căn phòng thay vì chèn giá trị không, giúp tránh phát sinh xung biên do đệm giá trị không gây méo đặc trưng MFCC. Toàn bộ các tham số chuẩn hóa và ngưỡng quyết định cụ thể của hai mô hình được tổng hợp trong Bảng 2.3.

Bảng 2.3: Tham số chuẩn hóa tín hiệu và ngưỡng quyết định của hai mô hình tại biên.

| Tham số xử lý và quyết định | Mô hình 1: Từ khóa đánh thức | Mô hình 2: Khẩu lệnh điều khiển |
| :--- | :--- | :--- |
| Phương pháp ước lượng biên độ chuẩn hóa | Trung vị 3 điểm trên 4 khung quét gần nhất | Phân vị 95 phần trăm năng lượng khung |
| Mức biên độ mục tiêu và giới hạn khuếch đại | Đích 24500, khuếch đại tối đa 14 lần | Chuẩn hóa tuyến tính về toàn dải chuẩn |
| Ngưỡng năng lượng đầu vào tối thiểu | Đỉnh thô tối thiểu 160, sau khuếch đại 2000 | Căn chỉnh tâm và dịch chuyển ±2000 mẫu |
| Xử lý khoảng trống biên khung | Giữ liên tục theo cửa sổ trượt 250 ms | Lấp bằng đoạn nhiễu nền êm nhất đo được |
| Cơ chế chống kích hoạt nhầm | Khóa 350 ms khi lớp gần âm >= 0.70 hoặc gấp 1.5 lần từ khóa | Yêu cầu nhãn lệnh >= 0.65 và vượt nhãn kế tiếp >= 0.20 |
| Điều kiện xác nhận đầu ra | Đơn khung >= 0.88 (hoặc 0.75 nếu trội nền), hay 2 khung >= 0.50 (trung bình >= 0.68, gần âm <= 0.15) | Khớp lệnh thực thi CoAP tại biên; ngược lại chuyển sang AI Cloud |

---

## 2.5. Phương pháp xử lý giọng nói và điều khiển thiết bị

### 2.5.1. Tiền xử lý âm thanh và phát hiện tiếng nói

Tín hiệu PCM 16 kHz đọc về từ micro chứa đồng thời thành phần dịch điện áp một chiều, tiếng ù tần số cực thấp từ thiết bị điện và tạp âm phòng biến thiên theo thời gian. Luồng thu âm được dẫn qua đường ống tiền xử lý trước khi chia tới khối AI biên và khối truyền mạng như sơ đồ Hình 2.20.

![Hình 2.20: Sơ đồ đường ống tiền xử lý âm thanh và phát hiện tiếng nói](report_assets/diagrams_png/Hinh_2.18_Duong_ong_tien_xu_ly_am_thanh.png)

*Hình 2.20: Đường ống tiền xử lý tín hiệu âm thanh và phát hiện tiếng nói (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.18_Duong_ong_tien_xu_ly_am_thanh.drawio`).*

Trên Hình 2.20, tín hiệu từ micro đi qua bộ lọc thông cao IIR Butterworth bậc hai với tần số cắt 120 Hz để loại bỏ thành phần một chiều và tiếng ồn ù thấp mà không ảnh hưởng năng lượng cơ bản của tiếng nói. Dòng âm thanh sạch sau đó rẽ song song qua ba khối chức năng: khối tách tiếng nói WebRTC VAD cấu hình ở chế độ lọc Mode 3 phân tích từng khung 30 ms đã khuếch đại bốn lần; khối ước lượng mức nhiễu nền thích nghi dùng bộ lọc trung bình trượt EMA tự co giãn ngưỡng theo độ ồn thực tế của phòng; và bộ đệm vòng giữ âm trước khi nói Pre-roll dung lượng 480 ms. Với bộ đệm Pre-roll này, ngay khi VAD phát hiện tiếng nói ở âm tiết đầu tiên, toàn bộ đoạn phụ âm mở đầu vốn đã trượt qua trước thời điểm kích hoạt vẫn được nối nguyên vẹn vào luồng thoại gửi đi.

### 2.5.2. Thiết kế máy trạng thái xử lý giọng nói

Toàn bộ vòng đời tương tác giọng nói giữa người dùng, suy luận tại biên và dịch vụ đám mây phải phối hợp chặt chẽ giữa chiều thu micro và chiều phát loa để tránh hiện tượng thiết bị tự nghe lại chính âm thanh chuông báo hoặc giọng nói phản hồi do mình phát ra. Bài toán được giải quyết bằng máy trạng thái hữu hạn bốn trạng thái như Hình 2.21.

![Hình 2.21: Sơ đồ máy trạng thái hữu hạn xử lý tương tác giọng nói](report_assets/diagrams_png/Hinh_2.19_May_trang_thai_xu_ly_giong_noi.png)

*Hình 2.21: Máy trạng thái hữu hạn điều phối luồng xử lý giọng nói biên và đám mây (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.19_May_trang_thai_xu_ly_giong_noi.drawio`).*

Ở trạng thái mặc định ban đầu (trạng thái 1 trên Hình 2.21), thiết bị chỉ chạy Mô hình 1 đánh thức tại biên và không gửi bất kỳ dữ liệu âm thanh nào ra mạng. Ngay khi nhận diện đúng từ khóa "Hey Cherry", máy chuyển sang trạng thái 2 lắng nghe khẩu lệnh biên trong 4.02 giây, phát một âm chuông ngắn 450 ms xác nhận và áp đặt khoảng tạm tắt thu micro 680 ms để tránh tiếng dội chuông khỏi khung thu âm khẩu lệnh. Nếu người dùng khớp một trong bốn lệnh biên hoặc hết thời gian chờ hay chạm nút hủy, máy quay ngay về trạng thái chờ ban đầu.

Trường hợp câu nói vượt quá tập khẩu lệnh biên, hoặc người dùng chủ động bấm nút vật lý hay chạm biểu tượng AI trên màn hình để hỏi đáp trực tiếp, hệ thống kiểm tra trạng thái kết nối Wi-Fi để chuyển sang trạng thái 3 truyền thoại đám mây. Nếu mất mạng, thiết bị báo lỗi kết nối ngắn gọn và quay về trạng thái chờ đánh thức trong khi toàn bộ luồng điều khiển tại biên vẫn hoạt động bình thường. Khi có mạng, 480 ms âm thanh từ Pre-roll cùng luồng thoại tiếp theo được truyền liên tục tới khi người dùng dứt câu (im lặng 1800 ms, chạm giới hạn tối đa 15 giây hoặc người dùng chủ động nhấn nút chốt gửi ngay trên màn hình khi ở môi trường ồn). Sang trạng thái 4 phát phản hồi, khối thu micro được tạm ngừng thu âm trong suốt thời gian phát loa để tránh vọng âm, kèm bộ định thời bảo vệ Watchdog 15 giây tự động giải phóng máy trạng thái về chu trình mới ngay cả khi kết nối mạng bị treo đột ngột.

### 2.5.3. Giao tiếp Gemini Live API và bộ đệm âm thanh

Để thiết lập kênh đàm thoại song công hai chiều ổn định bằng tiếng Việt qua giao thức WebSocket TLS với Gemini Live API (phiên làm việc cấu hình tiếng Việt và khai báo ba công cụ điều khiển công tắc, chỉnh đèn, đọc cảm biến kèm ngưỡng ngắt lượt nói phía máy chủ 1200 ms), hệ thống thiết kế luồng truyền nhận và ổn định phát âm thanh theo sơ đồ Hình 2.22.

![Hình 2.22: Sơ đồ luồng giao tiếp Gemini Live API và bộ đệm bù trễ phát âm thanh](report_assets/diagrams_png/Hinh_2.20_Luong_giao_tiep_Gemini_Live_va_bo_dem.png)

*Hình 2.22: Kiến trúc truyền nhận song công WebSocket TLS và bộ đệm phát âm thanh bù trễ mạng (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.20_Luong_giao_tiep_Gemini_Live_va_bo_dem.drawio`).*

Kiến trúc trên Hình 2.22 tập trung giải quyết ba vấn đề kỹ thuật lớn của luồng thoại thời gian thực:

#### a) Tuần tự ghi TLS và giữ phiên kết nối
Trên đường truyền WebSocket gửi lên máy chủ, cả luồng khung âm thanh Base64 đóng gói theo chu kỳ 180 ms lẫn bản tin phản hồi kết quả thực thi hàm điều khiển thiết bị có thể phát sinh đồng thời từ các tác vụ khác nhau. Để khung dữ liệu TLS không bị xé lẻ hoặc đan xen gây đứt phiên, mọi thao tác ghi đều bắt buộc đi qua một điểm ghi duy nhất khóa bằng Mutex. Đồng thời, nhằm loại bỏ độ trễ vài trăm mili giây đến hơn một giây do bắt tay TLS lặp đi lặp lại ở các câu hỏi kế tiếp nhau, hệ thống chủ động mở kết nối ngay thời điểm bắt đầu lượt nói và duy trì trạng thái kết nối chờ trong 15 giây sau khi phát xong phản hồi.

#### b) Tách lắp khung mạng và xử lý lệnh
Ở chiều nhận về, việc gọi lệnh CoAP xuống mạng Thread hoặc giải mã âm thanh ngay bên trong tác vụ đọc socket sẽ làm tắc nghẽn luồng thu gói tin từ Internet khi nút mạng phản hồi chậm. Giải pháp thiết kế chia đôi công việc: tác vụ mạng chỉ lắp ghép đầy đủ từng thông điệp WebSocket theo đúng cấu trúc tiêu chuẩn RFC 6455 vào vùng đệm 256 KB rồi đẩy ngay sang hàng đợi 768 KB trên PSRAM, nhường toàn bộ phần khử trùng lặp mã định danh gọi hàm, gửi lệnh Thread và giải mã dữ liệu âm thanh PCM 24 kHz cho tác vụ ưu tiên cao hơn xử lý độc lập.

#### c) Bộ đệm phát loa và bù trễ
Giọng nói trả về từ máy chủ Internet có tốc độ đến không đều do biến động băng thông Wi-Fi, rất dễ gây khựng hoặc rè loa nếu đưa thẳng ra bộ phát DMA phần cứng. Hệ thống đặt một bộ đệm vòng 1 MB trên PSRAM đóng vai trò bộ đệm trung gian cho luồng 24 kHz: trước khi bắt đầu phát bất kỳ câu trả lời mới nào, hệ thống nạp sẵn tối thiểu 900 ms âm thanh (hoặc tự xả với câu ngắn quá ngưỡng chờ 1200 ms) rồi mới mở phát loa. Nếu đường truyền Internet đột ngột sụt tốc độ làm bộ đệm cạn sâu dưới mốc 450 ms, hệ thống chủ động tạm dừng phát một nhịp ngắn để nạp bù lại 400 ms âm thanh (giới hạn chờ tối đa 500 ms), bảo đảm giọng tiếng Việt phát ra loa rõ ràng và liền mạch.

### 2.5.4. Cơ chế đồng bộ trạng thái thiết bị

Khi đồng thời tồn tại bốn kênh điều khiển độc lập gồm giọng nói tại biên, gọi hàm Gemini Live API, màn hình cảm ứng kết hợp nút nhấn vật lý và điều khiển từ xa trên ThingsBoard Cloud, hệ thống phải xử lý bài toán tranh chấp thứ tự sự kiện trên hai môi trường truyền thông có độ trễ chênh lệch nhau lớn (mạng Wi-Fi/Internet có thể trễ hàng trăm mili giây trong khi mạng Thread nội bộ thường đáp ứng nhanh hơn nhưng lại có chu kỳ tái truyền khi gặp nhiễu vô tuyến). Để tránh xung đột dữ liệu giữa bốn luồng vào và ba đích hiển thị, cơ chế đồng bộ được thiết kế theo mô hình Hình 2.23.

![Hình 2.23: Sơ đồ cơ chế đồng bộ trạng thái bốn kênh qua bộ điều phối tập trung](report_assets/diagrams_png/Hinh_2.23_Dong_bo_trang_thai_bon_kenh.png)

*Hình 2.23: Sơ đồ cơ chế đồng bộ trạng thái bốn kênh qua bộ điều phối tập trung (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.23_Dong_bo_trang_thai_bon_kenh.drawio`).*

Trên Hình 2.23, bộ điều phối trạng thái tập trung quản lý bản ghi gốc duy nhất trong bộ nhớ được bảo vệ bằng khóa Mutex, ngăn chặn trường hợp hai kênh cùng thay đổi giá trị công tắc hoặc độ sáng đèn tại cùng một thời điểm làm lệch dữ liệu giữa màn hình với trạng thái vật lý. Ngay khi nhận lệnh hợp lệ từ bất kỳ kênh đầu vào nào, bộ điều phối cập nhật bản ghi gốc trước tiên rồi đồng loạt phát lệnh CoAP tới nút mạng, cập nhật lại giao diện màn hình và xuất bản dữ liệu lên ThingsBoard, tránh lặp vòng thông báo ngược về kênh vừa khởi phát lệnh.

Do quá trình truyền tin trên mạng Thread diễn ra bất đồng bộ giữa lệnh điều khiển gửi xuống và bản tin báo cáo định kỳ gửi về từ nút thiết bị, một bản tin báo cáo cũ rời nút ngay trước thời điểm cập nhật lệnh mới vẫn có thể tới cổng CoAP trung tâm sau khi bộ điều phối vừa đổi trạng thái mục tiêu, gây ra hiện tượng giao diện nhảy ngược về giá trị cũ rồi mới đảo lại. Để khắc phục xung đột thời gian này trong thiết kế phần mềm, bộ điều phối gắn cho mỗi nút thiết bị thực thi một khoảng chờ chống cập nhật cũ kéo dài 3.6 giây tính từ thời điểm phát lệnh CoAP (và xóa bỏ ngay khi nhận được gói xác nhận hoàn tất từ nút mạng). Khoảng thời gian 3.6 giây được tính toán vừa đủ bao phủ chu kỳ tái truyền tối đa của một gói tin CoAP có xác nhận qua mạng đa chặng, loại bỏ mọi bản tin báo cáo thuộc chu kỳ cũ mang giá trị đối nghịch với trạng thái đích nhưng vẫn đủ ngắn để tiếp nhận bình thường thao tác nhấn nút vật lý kế tiếp từ người dùng. Song song đó, hệ thống tách biệt luồng đồng bộ trạng thái phần cứng khỏi trải nghiệm âm thanh bằng tùy chọn bật tắt phản hồi giọng nói lưu bền vững trong NVS, giữ nguyên sự đồng bộ đầy đủ giữa các thiết bị ngay cả khi người dùng tắt âm thanh xác nhận.

---

## 2.6. Giao diện người dùng và quản lý thiết bị

### 2.6.1. Giao diện điều khiển trên màn hình cảm ứng

Giao diện đồ họa tại chỗ trên màn hình màu TFT 2.8 inch được thiết kế hướng tới thao tác trực quan bằng tiếng Việt có dấu trên năm màn hình và hộp thoại. Lưu đồ chuyển đổi trạng thái giữa năm màn hình được trình bày ở Hình 2.24, còn khung bố cục chi tiết các thành phần hiển thị trên từng màn hình được minh họa tại Hình 2.25.

![Hình 2.24: Sơ đồ chuyển đổi các màn hình giao diện cảm ứng LVGL](report_assets/diagrams_png/Hinh_2.21_Luong_giao_dien_man_hinh_cam_ung.png)

*Hình 2.24: Lưu đồ chuyển đổi năm màn hình giao diện cảm ứng trên thiết bị trung tâm (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.21_Luong_giao_dien_man_hinh_cam_ung.drawio`).*

![Hình 2.25: Khung bố cục năm màn hình giao diện cảm ứng trên màn hình TFT](report_assets/diagrams_png/Hinh_2.24_Khung_giao_dien_man_hinh_LVGL.png)

*Hình 2.25: Khung bố cục năm màn hình giao diện cảm ứng LVGL (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.24_Khung_giao_dien_man_hinh_LVGL.drawio`).*

Kết hợp lưu đồ Hình 2.24 và khung bố cục Hình 2.25, lúc mới cấp nguồn màn hình khởi động hiện biểu tượng hệ thống kèm thanh tiến trình phần trăm phản ánh từng bước nạp phần cứng âm thanh, màn hình và ngăn xếp mạng. Trường hợp chưa có thông tin Wi-Fi gia đình trong NVS, màn hình chuyển sang màn hình cấu hình hiển thị mã QR kết hợp thông tin điểm phát tạm thời SoftAP để người dùng quét kết nối nhanh bằng điện thoại. Khi vận hành bình thường, màn hình chờ hiển thị nổi bật giờ địa phương đồng bộ qua SNTP, ngày tháng, nhiệt độ và độ ẩm phòng kèm biểu tượng tình trạng Wi-Fi và số nút Thread đang kết nối.

Khi chạm vào màn hình chờ, người dùng đi vào bảng điều khiển chính gồm thanh trạng thái phía trên (hiển thị cường độ sóng Wi-Fi, đồng hồ, số nút Thread kết nối và nút thêm thiết bị mới), nút chạm AI ở góc dưới bên phải kích hoạt nhanh hội thoại đám mây cùng thanh điều hướng ba thẻ chức năng tách biệt ở cạnh dưới: thẻ thiết bị điều khiển công tắc, thanh trượt độ sáng đèn và giữ lâu để gỡ bỏ nút; thẻ môi trường hiển thị nhiệt độ, độ ẩm khổ lớn kèm cảnh báo khi thiếu hoặc quá hạn cảm biến; thẻ hệ thống hiển thị địa chỉ mạng, trạng thái đám mây, công tắc bật tắt phản hồi giọng nói và nút đổi cấu hình Wi-Fi. Khi mở hộp thoại thêm thiết bị Thread, giao diện đếm ngược 60 giây để người dùng nhấn giữ nút cấu hình trên nút mạng, đồng thời liệt kê tên phần cứng kèm cường độ sóng vô tuyến thực tế của từng nút dò thấy để duyệt ghép nối chính xác. Bất kể đang đứng ở màn hình nào, khi kích hoạt giọng nói, cửa sổ thoại nổi lên hiển thị 9 thanh sóng âm chuyển động theo cường độ tiếng nói, thông báo trạng thái lắng nghe hoặc thời gian nhận dạng tại chỗ và bố trí hai nút bấm lớn chốt gửi câu ngay khi ở phòng ồn hoặc hủy lượt thoại bất kỳ lúc nào. Nếu quá 90 giây không có thao tác chạm, độ sáng màn hình tự hạ về mức 30 phần trăm và trở lại màn hình chờ để tiết kiệm điện năng.

### 2.6.2. Giám sát và điều khiển trên ThingsBoard Cloud

Để hỗ trợ giám sát chuỗi thời gian và điều khiển thiết bị từ xa qua Internet, thiết bị trung tâm kết nối an toàn với nền tảng ThingsBoard Cloud qua giao thức MQTT xác thực bằng mã truy cập thiết bị, tự động thiết lập khi có kết nối Wi-Fi hợp lệ và duy trì gói giữ kết nối chu kỳ 30 giây. Mô hình trao đổi thông tin giữa bộ điều phối trạng thái tập trung và các thành phần lõi của ThingsBoard được thiết kế theo chuẩn MQTT Device API như Hình 2.26.

![Hình 2.26: Sơ đồ trao đổi dữ liệu và điều khiển trên nền tảng ThingsBoard Cloud](report_assets/diagrams_png/Hinh_2.22_Trao_doi_du_lieu_ThingsBoard.png)

*Hình 2.26: Sơ đồ trao đổi dữ liệu đo lường, thuộc tính thiết bị và gọi thủ tục hai chiều RPC với ThingsBoard Cloud (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_2.22_Trao_doi_du_lieu_ThingsBoard.drawio`).*

Trên Hình 2.26, ngay sau khi thiết lập phiên MQTT thành công, trình khách trên thiết bị trung tâm gửi nhóm thuộc tính định danh thiết bị gồm địa chỉ vật lý, phiên bản phần mềm và chủng loại thiết bị tới cổng tiếp nhận MQTT Transport. Trong suốt quá trình vận hành, toàn bộ giá trị nhiệt độ, độ ẩm phòng cùng trạng thái đóng ngắt công tắc và mức độ sáng đèn được đóng gói JSON gửi qua kênh Telemetry để chuỗi luật Rule Engine và dịch vụ lõi Core Service lưu vào cơ sở dữ liệu chuỗi thời gian phục vụ hiển thị đồ thị lịch sử trên bảng giám sát Dashboard. Để tiết kiệm băng thông và tránh tạo bản ghi dư thừa, bộ điều phối khử bản tin trùng lặp theo trạng thái gần nhất và chỉ gửi cập nhật mới khi nhiệt độ lệch tối thiểu 0.15 độ C hoặc độ ẩm lệch tối thiểu 0.8 phần trăm. Ở chiều ngược lại, các nút bấm và thanh trượt trên Dashboard gửi yêu cầu theo cơ chế gọi thủ tục hai chiều RPC để đóng ngắt công tắc, đặt mức sáng đèn hoặc truy vấn nhanh trạng thái toàn hệ thống; bộ điều phối lập tức thực thi lệnh CoAP xuống mạng Thread Mesh, kích hoạt khoảng chờ chống cập nhật cũ 3.6 giây và gửi bản tin xác nhận kết quả thực thi về lại Dashboard.

---

## 2.7. Kết luận chương 2

Các phân tích thiết kế trong Chương 2 đã xác lập một kiến trúc hệ thống đồng bộ và có cơ sở kỹ thuật rõ ràng cho mọi thành phần. Về phần cứng và mạng truyền thông, giải pháp tách vi điều khiển xử lý chính khỏi chip vô tuyến RCP giải quyết bài toán giao thoa băng tần 2.4 GHz, trong khi các cơ chế phân giải địa chỉ ba tầng, phân loại bản tin CoAP có xác nhận và giám sát trực tuyến độc lập khắc phục các điểm nghẽn thường gặp trong mạng Thread Mesh. Về phần mềm và xử lý thông minh, việc tách tác vụ đa nhân theo nhân giao thức và nhân âm thanh, kết hợp chiến lược bộ nhớ hai tầng ưu tiên DMA cùng hai mô hình nhận dạng biên nối tiếp và cơ chế đồng bộ bốn kênh có khóa chống cập nhật cũ tạo thành bản thiết kế hoàn chỉnh sẵn sàng đưa vào triển khai, huấn luyện và đánh giá thực nghiệm ở Chương 3.

---
# CHƯƠNG 3: TRIỂN KHAI VÀ ĐÁNH GIÁ HỆ THỐNG

Chương 3 trình bày kết quả triển khai toàn bộ bản thiết kế ở Chương 2 thành hệ thống hoàn chỉnh ngoài thực tế, bao gồm hoàn thiện và đưa vào vận hành thiết bị điều khiển trung tâm, thiết lập mạng Thread Mesh với ba nút thiết bị, xây dựng giao diện màn hình cảm ứng TFT và bảng giám sát ThingsBoard Cloud, cùng quá trình huấn luyện và kiểm thử hai mô hình nhận dạng giọng nói trên Edge Impulse Studio. Cuối chương là tổng hợp các kết quả vận hành thực tế, đánh giá hiệu năng, hạn chế và hướng phát triển của đồ án.

## 3.1. Triển khai hệ thống thực tế

### 3.1.1. Triển khai thiết bị điều khiển trung tâm

Phần cứng thiết bị điều khiển trung tâm đã được lắp ráp hoàn chỉnh từ bo mạch xử lý ESP32-S3, mạch thu phát vô tuyến ESP32-H2, micro số INMP441, mạch khuếch đại công suất MAX98357A nối loa, màn hình màu cảm ứng ST7789V 2.8 inch và nút nhấn kích hoạt vật lý. Trong quá trình lắp mạch, hai đường nối tiếp truyền thông giữa vi điều khiển chủ và mạch vô tuyến được đi dây ngắn kèm tiếp đất chung ổn định để tránh nhiễu khi sóng Wi-Fi và Thread chạy song song; micro được đặt hướng về phía người nói và tách xa loa nhằm hạn chế vọng âm, đồng thời tách biệt đường truyền hiển thị với cảm ứng nhằm giữ thao tác chạm ổn định và nhạy.

> [CHÈN HÌNH 3.1: Ảnh chụp toàn cảnh thiết bị điều khiển trung tâm hoàn thiện đang hoạt động trên bàn thử nghiệm (hiển thị màn hình chính, micro thu âm và loa phát)]

> [CHÈN HÌNH 3.2: Ảnh chụp cận cảnh cấu trúc đấu nối phần cứng bên trong của thiết bị điều khiển trung tâm]

Sau khi nạp chương trình hoàn chỉnh lên hai bo mạch của thiết bị trung tâm, hệ thống khởi động ổn định qua thanh tiến trình phần trăm ngay trên màn hình. Ở lần cấp nguồn đầu tiên chưa có thông tin mạng gia đình, thiết bị tự mở điểm phát Wi-Fi cấu hình tạm thời và hiển thị mã QR kèm tên điểm phát cùng mã xác thực trên màn hình như Hình 3.3 để người dùng quét kết nối nhanh bằng ứng dụng ESP SoftAP trên điện thoại; người dùng cũng có thể chủ động đổi mạng Wi-Fi bất kỳ lúc nào ngay trong phần cài đặt. Khi vào mạng thành công, thiết bị tự động đồng bộ đồng hồ địa phương qua SNTP, mở kết nối tới ThingsBoard Cloud và Gemini Live API, đồng thời luôn giữ luồng nhận dạng từ khóa đánh thức chạy thường trực ngay tại mạch.

![Hình 3.3: Màn hình hiển thị mã QR và thông tin cấu hình Wi-Fi ban đầu qua ứng dụng ESP SoftAP](report_assets/reference_images/Hinh_3.3_Cau_hinh_WiFi_QR.png)

*Hình 3.3: Giao diện màn hình cấu hình Wi-Fi ban đầu hiển thị mã QR, tên điểm phát SoftAP và mã xác thực trên thiết bị điều khiển trung tâm.*

### 3.1.2. Triển khai mạng Thread Mesh

Mạng lưới không dây tại chỗ được triển khai thực tế với ba nút thiết bị đặt tại các vị trí độc lập trong phòng để kiểm chứng khả năng điều khiển và thu thập dữ liệu đa điểm. Nút công tắc thông minh ghép nối giữa bo mạch ESP32-H2 với mô đun Relay 1 kênh trực tiếp đóng ngắt tải bóng đèn thật, đi kèm đèn báo và nút nhấn bật tắt tại chỗ. Nút đèn điều sáng dùng ESP32-C6 điều chỉnh độ sáng êm và ổn định cho tải đèn LED theo phần trăm kèm nút nhấn điều khiển. Nút cảm biến môi trường gắn cảm biến nhiệt độ, độ ẩm DHT11 lên bo mạch ESP32-C6 kèm đèn báo trạng thái kết nối mạng.

> [CHÈN HÌNH 3.4: Ảnh chụp thực tế nút công tắc thông minh kết nối mô đun Relay 1 kênh đang đóng ngắt tải thử nghiệm]

> [CHÈN HÌNH 3.5: Ảnh chụp thực tế nút đèn điều sáng điều chỉnh độ sáng tải LED]

> [CHÈN HÌNH 3.6: Ảnh chụp thực tế nút cảm biến môi trường gắn cảm biến nhiệt độ, độ ẩm DHT11 và đèn trạng thái]

Sau khi nạp chương trình cho mạch vô tuyến và cả ba nút mạng, thiết bị trung tâm tự khởi tạo mạng Thread Mesh riêng và đóng vai trò điều phối toàn mạng. Thực tế kiểm chứng cho thấy cả hai phương thức ghép nối đều hoạt động ổn định: nhấn giữ nút trên từng nút thiết bị hoặc bật tắt nguồn ba lần liên tiếp đối với nút đèn điều sáng, kết hợp mở mục thêm thiết bị trên màn hình cảm ứng để quét và kết nối từng nút vào mạng. Sau khi hoàn tất ghép nối, các nút tự đăng ký danh tính và hiển thị đầy đủ trạng thái trực tuyến cả ba nút trên bảng điều khiển trung tâm như minh họa ở Hình 3.7: thẻ Thiết bị hiển thị trạng thái công tắc đang bật và đèn điều sáng ở mức 17 phần trăm, còn thẻ Môi trường cập nhật trực tiếp nhiệt độ 25.5 độ C và độ ẩm 65 phần trăm từ nút cảm biến cùng chỉ số kết nối đủ ba thiết bị và cường độ sóng Wi-Fi trên thanh trạng thái.

![Hình 3.7: Màn hình thiết bị trung tâm hiển thị trạng thái kết nối đủ ba nút mạng Thread Mesh](report_assets/reference_images/Hinh_3.7_Man_hinh_3_nut_Thread_truc_tuyen.png)

*Hình 3.7: Giao diện bảng điều khiển trên thiết bị trung tâm hiển thị kết nối đủ 3 nút Thread Mesh với trạng thái công tắc, đèn điều sáng ở thẻ Thiết bị và thông số nhiệt ẩm ở thẻ Môi trường.*

### 3.1.3. Triển khai giao diện điều khiển

#### a) Giao diện trên màn hình cảm ứng TFT

Giao diện tại chỗ trên màn hình màu 2.8 inch đã hoàn thiện bộ phông chữ tiếng Việt có dấu rõ nét và cân chỉnh chuẩn tọa độ chạm bốn góc như tổng hợp qua sáu màn hình thực tế ở Hình 3.8. Màn hình khởi động hiển thị tên thiết bị và thanh tiến trình từ 0 đến 100 phần trăm cho từng bước nạp hệ thống. Màn hình chờ hiển thị rõ giờ địa phương, thứ và ngày tháng, số nút đang kết nối trong mạng, nhiệt độ, độ ẩm phòng cùng biểu tượng trạng thái Wi-Fi. Bảng điều khiển bố trí thanh trạng thái phía trên (hiển thị cường độ sóng Wi-Fi, đồng hồ, tổng số nút kết nối và nút dấu cộng thêm thiết bị), nút chạm nhanh AI ở góc dưới bên phải cùng thanh điều hướng ba thẻ chức năng phía dưới (Thiết bị, Môi trường và Hệ thống) hỗ trợ bật tắt công tắc, điều chỉnh mức sáng đèn, theo dõi dữ liệu môi trường, thêm hoặc xóa nút Thread, bật tắt phản hồi giọng nói khi chạy lệnh và đổi cấu hình Wi-Fi. Hộp thoại thêm thiết bị hiển thị bộ đếm thời gian ghép nối kèm hướng dẫn nhấn giữ nút cấu hình, còn cửa sổ thoại hiển thị nổi 9 thanh sóng âm chuyển động theo giọng nói kèm thông báo trạng thái lắng nghe và hai nút cảm ứng lớn để gửi ngay câu thoại trong môi trường ồn hoặc hủy lượt thoại bất kỳ lúc nào.

![Hình 3.8: Bộ ảnh chụp thực tế các màn hình giao diện cảm ứng TFT trên thiết bị trung tâm](report_assets/reference_images/Hinh_3.8_Bo_man_hinh_TFT_thuc_te.png)

*Hình 3.8: Bộ ảnh chụp thực tế các màn hình hiển thị trên TFT gồm màn hình khởi động, màn hình chờ, thẻ Thiết bị, thẻ Môi trường, hộp thoại ghép nối Thread và cửa sổ thoại sóng âm.*

#### b) Giao diện trên nền tảng ThingsBoard

Trên nền tảng ThingsBoard Cloud, bảng điều khiển trực tuyến (DATN Dashboard) đã được dựng hoàn chỉnh và liên kết ổn định với thiết bị trung tâm như minh họa ở Hình 3.9. Giao diện hiển thị trực quan giá trị nhiệt độ, độ ẩm tức thời, mặt đồng hồ điều chỉnh độ sáng đèn LED, công tắc điều khiển Relay cùng đồ thị lịch sử biến thiên thông số theo thời gian thực đồng bộ hai chiều với phần cứng tại chỗ.

![Hình 3.9: Giao diện bảng giám sát chuỗi thời gian và điều khiển thiết bị trực tuyến trên nền tảng ThingsBoard Cloud](report_assets/reference_images/Hinh_3.9_ThingsBoard_Dashboard.png)

*Hình 3.9: Giao diện bảng giám sát thông số nhiệt độ, độ ẩm, điều khiển đèn và rơ-le cùng biểu đồ lịch sử trên nền tảng ThingsBoard Cloud.*

---

## 3.2. Xây dựng và đánh giá mô hình học máy nhận dạng từ khóa

### 3.2.1. Thu thập dữ liệu và huấn luyện mô hình

Tập dữ liệu huấn luyện hai mô hình giọng nói tại biên được chuẩn bị bằng cụm công cụ thu thập và chuẩn hóa dữ liệu của đồ án: thu trực tiếp qua micro INMP441 gắn trên thiết bị trung tâm để mô hình học đúng dải đáp tuyến phần cứng thật, kết hợp chuyển đổi hàng loạt bản ghi giọng nói nam nữ đa dạng từ điện thoại di động về cùng định dạng WAV 16 kHz đơn kênh 16 bit. Toàn bộ dữ liệu được tải lên hai dự án trên Edge Impulse Studio gồm 1319 mẫu (tổng thời lượng 29 phút 22 giây, tạo thành 3062 cửa sổ trượt) cho mô hình từ khóa đánh thức và 1298 mẫu (tổng thời lượng 29 phút 54 giây, tạo thành 2204 cửa sổ) cho mô hình khẩu lệnh điều khiển. Trong quá trình huấn luyện, hệ thống phân chia theo tỷ lệ 80 phần trăm mẫu để cập nhật trọng số và 20 phần trăm mẫu kiểm định độc lập để đánh giá chất lượng. Giao diện trích xuất đặc trưng MFCC thực tế và biểu đồ phân cụm dữ liệu trên không gian đặc trưng của hai dự án được thể hiện ở Hình 3.10 và Hình 3.11.

![Hình 3.10: Giao diện thông số và phổ đặc trưng MFCC của hai dự án trên Edge Impulse Studio](report_assets/reference_images/Hinh_3.10_EI_MFCC_Thuc_te.png)

*Hình 3.10: Giao diện thiết lập tham số khối trích xuất đặc trưng MFCC và ma trận hệ số cepstral của mô hình từ khóa đánh thức và mô hình khẩu lệnh trên Edge Impulse Studio.*

![Hình 3.11: Thống kê tập dữ liệu và phân cụm không gian đặc trưng của hai mô hình trên Edge Impulse Studio](report_assets/reference_images/Hinh_3.11_EI_Tap_du_lieu_va_Phan_cum.png)

*Hình 3.11: Thống kê số lượng cửa sổ dữ liệu và biểu đồ phân cụm không gian đặc trưng của hai mô hình trên công cụ Feature Explorer.*

Quan sát Hình 3.10, cả hai dự án đều giữ đồng bộ cấu hình 16 hệ số MFCC, 32 bộ lọc Mel, FFT 256 điểm, khung 20 ms bước dịch 15 ms, bộ lọc cắt thấp 80 Hz và hệ số nhấn trước 0.98 như thiết kế ở Chương 2. Trên Hình 3.11, không gian đặc trưng cho thấy cụm mẫu từ khóa đánh thức tách biệt tương đối rõ khỏi vùng hội thoại tự do và tiếng ồn nền, trong khi các cụm khẩu lệnh điều khiển có sự phân tách theo cặp âm tiết đầu ("bật" và "tắt") lẫn tên thiết bị ("đèn" và "công tắc"). Sau quá trình huấn luyện mạng CNN kèm bước tăng cường dữ liệu bằng tạp âm nền phòng và dịch chuyển thời gian nhẹ, hai mô hình được lượng tử hóa toàn phần sang số nguyên 8 bit thông qua EON Compiler và tích hợp trực tiếp vào firmware thiết bị trung tâm. Bảng 3.1 thống kê chi tiết phân bố số mẫu và thời lượng từng nhãn dữ liệu của hai mô hình.

Bảng 3.1: Thống kê phân bố dữ liệu huấn luyện và kiểm định của hai mô hình trên Edge Impulse Studio.

| Mô hình | Nhãn dữ liệu | Số mẫu huấn luyện (80%) | Số mẫu kiểm định (20%) | Tổng thời lượng (giây) | Nguồn dữ liệu chính |
| :--- | :--- | :--- | :--- | :--- | :--- |
| Mô hình từ khóa đánh thức | Từ khóa "Hey Cherry" | 206 | 51 | 257 | Micro trên mạch và điện thoại |
| Mô hình từ khóa đánh thức | Nhóm từ gần âm | 219 | 55 | 274 | Từ phát âm gần giống tiếng Việt/Anh |
| Mô hình từ khóa đánh thức | Nhiễu nền môi trường | 99 | 25 | 398 | Âm thanh sinh hoạt thực tế |
| Mô hình từ khóa đánh thức | Từ ngẫu nhiên khác | 531 | 133 | 833 | Hội thoại ngoài từ khóa |
| Mô hình khẩu lệnh biên | Bật đèn | 178 | 44 | 266 | Micro trên mạch và điện thoại |
| Mô hình khẩu lệnh biên | Tắt đèn | 182 | 45 | 272 | Micro trên mạch và điện thoại |
| Mô hình khẩu lệnh biên | Bật công tắc | 185 | 46 | 277 | Micro trên mạch và điện thoại |
| Mô hình khẩu lệnh biên | Tắt công tắc | 184 | 46 | 276 | Micro trên mạch và điện thoại |
| Mô hình khẩu lệnh biên | Nhiễu nền môi trường | 98 | 25 | 348 | Âm thanh sinh hoạt thực tế |
| Mô hình khẩu lệnh biên | Câu nói khác | 212 | 53 | 355 | Câu nằm ngoài bốn khẩu lệnh |

### 3.2.2. Đánh giá và kiểm thử mô hình

Chất lượng nhận dạng của hai mô hình sau lượng tử hóa INT8 được đánh giá trực tiếp trên tập kiểm định 20 phần trăm trên Edge Impulse Studio kết hợp kiểm thử đọc lệnh thực tế trước micro của thiết bị ESP32-S3. Kết quả độ chính xác, ma trận nhầm lẫn từng lớp và mức tiêu thụ tài nguyên ước lượng qua EON Compiler của cả hai mô hình được minh họa trong Hình 3.12.

![Hình 3.12: Kết quả đánh giá, ma trận nhầm lẫn và hiệu năng EON Compiler của hai mô hình trên Edge Impulse Studio](report_assets/reference_images/Hinh_3.12_EI_Ma_tran_nham_lan_va_Hieu_nang.png)

*Hình 3.12: Ma trận nhầm lẫn trên tập kiểm định, các chỉ số F1/ROC và hiệu năng tài nguyên ước lượng bằng EON Compiler của hai mô hình nhận dạng tại biên.*

Từ kết quả trên Hình 3.12, Mô hình 1 đạt độ chính xác tổng thể 94.6 phần trăm với giá trị hàm mất mát 0.26, chỉ số diện tích dưới đường cong ROC đạt 0.99 và điểm F1 trung bình theo trọng số 0.95. Đáng chú ý, lớp từ khóa mục tiêu "Hey Cherry" đạt tỷ lệ phân loại đúng 100 phần trăm trên tập kiểm định (F1 đạt 0.97), lớp từ gần âm đạt 98.3 phần trăm và lớp nhiễu nền đạt 97.2 phần trăm, chứng tỏ việc bổ sung nhóm từ gần âm giúp phân tách ranh giới kích hoạt hiệu quả trước tạp âm sinh hoạt. Đối với Mô hình 2, độ chính xác trên tập kiểm định đạt 95.0 phần trăm với hàm mất mát 0.16, chỉ số ROC đạt 1.00 và điểm F1 trung bình theo trọng số đạt 0.95. Trong ma trận nhầm lẫn của Mô hình 2, hai khẩu lệnh bật công tắc và tắt đèn đều đạt tỷ lệ phân loại đúng 100 phần trăm (F1 lần lượt là 0.94 và 0.98), khẩu lệnh bật đèn đạt 97.4 phần trăm (F1 đạt 0.99) và lớp nhiễu nền đạt 95.9 phần trăm; lớp tắt công tắc đạt 91.7 phần trăm (F1 đạt 0.95) với tỷ lệ nhầm 6.3 phần trăm sang bật công tắc do hai cụm âm tiết chỉ khác nhau ở âm đầu khi đọc nhanh, phần sai khác nhỏ này tiếp tục được kiểm soát tại tầng hậu xử lý bằng ngưỡng khoảng cách xác suất tối thiểu 0.20 giữa nhãn cao nhất và nhãn kế tiếp như thiết kế ở Bảng 2.3.

Bảng 3.2 tổng hợp đầy đủ các chỉ số đánh giá mô hình và mức chiếm dụng tài nguyên bộ nhớ từ Edge Impulse Studio cùng kích thước Tensor Arena tĩnh từ mã nguồn biên dịch, riêng thời gian xử lý trọn chu trình MFCC và suy luận thực tế trên phần cứng ESP32-S3 được ghi nhận thêm khi đo nghiệm thu trên mạch. Bảng 3.3 ghi nhận kết quả kiểm thử đọc lệnh thực tế theo cự ly nói và độ ồn xung quanh.

Bảng 3.2: Chỉ số kiểm định và tài nguyên suy luận của hai mô hình lượng tử hóa trên thiết bị trung tâm.

| Chỉ số đánh giá | Mô hình từ khóa đánh thức | Mô hình khẩu lệnh điều khiển |
| :--- | :--- | :--- |
| Độ chính xác trên tập kiểm định | 94.6 % | 95.0 % |
| Giá trị hàm mất mát trên tập kiểm định | 0.26 | 0.16 |
| Chỉ số diện tích dưới đường cong ROC | 0.99 | 1.00 |
| Điểm F1 trung bình theo trọng số | 0.95 | 0.95 |
| Kích thước Tensor Arena tĩnh (INT8) | 4496 byte (xấp xỉ 4.39 KB) | 4880 byte (xấp xỉ 4.77 KB) |
| Bộ nhớ RAM đỉnh ước lượng (EON Compiler) | 22.9 KB | 23.3 KB |
| Bộ nhớ Flash chiếm dụng ước lượng (EON Compiler) | 59.2 KB | 61.1 KB |
| Thời gian suy luận mạng ước lượng (EON Compiler) | 13 ms | 13 ms |
| Thời gian trích xuất MFCC và suy luận thực đo trên ESP32-S3 | [BỔ SUNG] ms | [BỔ SUNG] ms |

Bảng 3.3: Kết quả kiểm thử nhận dạng thực tế trên thiết bị theo cự ly và độ ồn môi trường.

| Kịch bản thử nghiệm thực tế | Số lượt đọc thử | Tỷ lệ đánh thức đúng "Hey Cherry" (%) | Tỷ lệ nhận đúng 4 khẩu lệnh (%) | Số lần kích hoạt nhầm / giờ |
| :--- | :--- | :--- | :--- | :--- |
| Khoảng cách 0.5 m, phòng yên tĩnh (< 45 dB) | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| Khoảng cách 1.0 m, môi trường sinh hoạt (45 đến 55 dB) | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| Khoảng cách 1.5 m, có tiếng quạt hoặc hội thoại nền (55 đến 65 dB) | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |

---

## 3.3. Kết quả thực nghiệm và đánh giá

### 3.3.1. Kết quả triển khai hệ thống

Sau khi hoàn tất lắp ráp phần cứng, thiết lập mạng Thread Mesh và tích hợp phần mềm toàn hệ thống, các tình huống sử dụng thực tế đã vận hành ổn định và chứng minh được ba nhóm kết quả rõ nét sau:

#### a) Điều khiển giọng nói tiếng Việt tại chỗ kể cả khi mất Internet
Người dùng chỉ cần gọi từ khóa đánh thức "Hey Cherry", đợi tiếng chuông báo rồi đọc các khẩu lệnh bật tắt đèn hoặc công tắc. Thiết bị trung tâm nhận dạng trực tiếp ngay tại mạch, hiển thị thông báo đã thực hiện cục bộ kèm thời gian xử lý tại chỗ (như hai lượt thử nghiệm đạt 574 ms và 1156 ms minh họa ở Hình 3.13) và truyền lệnh qua mạng Thread Mesh làm công tắc rơ-le đóng ngắt tải điện hoặc đèn điều sáng đổi trạng thái ngay lập tức. Khi thử nghiệm ngắt kết nối Internet, toàn bộ thao tác đánh thức và điều khiển khẩu lệnh tại biên vẫn hoạt động bình thường không bị gián đoạn.

![Hình 3.13: Minh chứng giao diện xử lý khẩu lệnh giọng nói cục bộ tại biên kèm thời gian thực thi](report_assets/reference_images/Hinh_3.13_Demo_dieu_khien_tai_bien.png)

*Hình 3.13: Kết quả thực thi hai lượt khẩu lệnh giọng nói cục bộ trực tiếp tại biên với thời gian hoàn tất hiển thị trên màn hình lần lượt là 574 ms và 1156 ms.*

#### b) Giao tiếp ngữ nghĩa tự nhiên qua Gemini Live API và thao tác dự phòng phòng ồn
Với các câu nói tự do như yêu cầu chỉnh độ sáng đèn xuống một mức phần trăm cụ thể hay hỏi nhiệt độ và độ ẩm hiện tại trong phòng, hệ thống truyền luồng thoại hai chiều lên đám mây, thực thi đúng thay đổi xuống thiết bị và chuyển cửa sổ thoại sang trạng thái phản hồi giọng nói tiếng Việt qua loa như minh họa ở Hình 3.14. Khi thử nghiệm ở nơi nhiều tạp âm nền, nút bấm gửi ngay trên cửa sổ thoại giúp chốt câu lệnh trực tiếp mà không phải chờ tự động ngắt im lặng, đồng thời người dùng có thể hủy lượt thoại hoặc bật tắt giọng đọc xác nhận sau khi chạy lệnh tùy theo sở thích.

![Hình 3.14: Giao diện cửa sổ thoại khi hệ thống nhận và phát phản hồi từ Gemini Live API](report_assets/reference_images/Hinh_3.14_Demo_Gemini_Live_API.png)

*Hình 3.14: Cửa sổ thoại sóng âm hiển thị trạng thái phát câu trả lời bằng giọng nói tiếng Việt từ Gemini Live API trên thiết bị trung tâm.*

#### c) Đồng bộ trạng thái đa chiều và tự phục hồi mạng lưới Thread Mesh
Mọi thao tác bật tắt hoặc chỉnh độ sáng từ nút nhấn vật lý trên các nút thiết bị, chạm màn hình cảm ứng tại chỗ hay bấm trên bảng điều khiển web ThingsBoard Cloud đều cập nhật đồng nhất qua lại giữa ba phía mà không bị nhảy ngược trạng thái. Các thao tác ghép nối thiết bị mới qua nút nhấn lẫn chu kỳ đóng mở nguồn đều nhận diện đúng cường độ tín hiệu và tự động phát hiện nút ngoại tuyến khi mất nguồn rồi khôi phục đồng bộ ngay khi cấp điện trở lại.

> [CHÈN HÌNH 3.15: Ảnh chụp demo đồng bộ trạng thái hai chiều giữa màn hình TFT tại chỗ, nút nhấn vật lý trên mạch và bảng điều khiển từ xa ThingsBoard Cloud]

### 3.3.2. Đánh giá hiệu năng hệ thống

Hiệu năng vận hành của hệ thống được đánh giá dựa trên thời gian phản hồi toàn trình theo từng kênh điều khiển và mức tài nguyên bộ nhớ còn trống trên thiết bị trung tâm khi hoạt động liên tục.

![Hình 3.16: Khung biểu đồ so sánh phân rã độ trễ phản hồi toàn trình](report_assets/diagrams_png/Hinh_3.16_Bieu_do_so_sanh_do_tre.png)

*Hình 3.16: Khung biểu đồ so sánh phân rã độ trễ phản hồi giữa điều khiển tại biên, qua Gemini Live API và từ ThingsBoard Cloud (Tệp sơ đồ nguồn: `report_assets/diagrams/Hinh_3.16_Bieu_do_so_sanh_do_tre.drawio`).*

Bảng 3.4 tổng hợp các mốc thời gian xử lý từ lúc kết thúc câu lệnh tới khi thiết bị thay đổi trạng thái vật lý và hoàn tất phản hồi, còn Bảng 3.5 theo dõi dung lượng SRAM nội, PSRAM còn trống và tỷ lệ mất gói trong quá trình chạy thực tế.

Bảng 3.4: Bảng đo phân rã độ trễ phản hồi toàn trình của hệ thống.

| Công đoạn xử lý | Điều khiển tại biên | Điều khiển qua Gemini Live API | Điều khiển từ xa qua ThingsBoard |
| :--- | :--- | :--- | :--- |
| Phát hiện từ khóa / khởi phát phiên | [BỔ SUNG] ms | [BỔ SUNG] ms | Không áp dụng |
| Xử lý nhận dạng hoặc truyền tải đám mây | [BỔ SUNG] ms | [BỔ SUNG] ms | [BỔ SUNG] ms |
| Truyền lệnh điều khiển qua Thread Mesh tới nút | [BỔ SUNG] ms | [BỔ SUNG] ms | [BỔ SUNG] ms |
| Nạp bộ đệm âm thanh và phát câu trả lời | Không áp dụng | [BỔ SUNG] ms | Không áp dụng |
| Tổng thời gian phản hồi toàn trình | [BỔ SUNG] ms | [BỔ SUNG] ms | [BỔ SUNG] ms |

Bảng 3.5: Kết quả theo dõi dung lượng bộ nhớ và độ ổn định vận hành trên thiết bị trung tâm.

| Trạng thái vận hành của thiết bị trung tâm | SRAM nội còn trống (KB) | SRAM nội đáy tối thiểu (KB) | PSRAM còn trống (KB) | Tỷ lệ mất gói / lỗi kết nối |
| :--- | :--- | :--- | :--- | :--- |
| Trạng thái chờ mặc định (duy trì 3 nút Thread và IoT Cloud) | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] % |
| Trạng thái tải đỉnh (truyền nhận thoại đám mây kèm hiển thị UI) | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] % |
| Vận hành liên tục dài hạn | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |

### 3.3.3. Đánh giá tổng quan và hướng phát triển

Từ kết quả thiết kế và thử nghiệm thực tế, hệ thống đã đáp ứng đầy đủ mục tiêu đặt ra của đồ án. Kiến trúc AI hai tầng kết hợp giữa mô hình nhỏ tại biên và Gemini Live API giúp thiết bị vừa giữ được tốc độ xử lý tức thì và khả năng điều khiển ngoại tuyến cho các thao tác thường ngày, vừa trò chuyện tự nhiên bằng tiếng Việt với câu lệnh tự do. Cách phân chia tác vụ sang hai nhân xử lý riêng biệt kết hợp đưa các bộ đệm lớn lên PSRAM giúp luồng thu phát âm thanh giữ được sự ổn định khi chạy đồng thời màn hình cảm ứng, mã hóa mạng và kết nối đám mây. Việc tách riêng chip vô tuyến cho Thread Mesh cũng giúp hai đường sóng không dây 2.4 GHz vận hành song song ổn định cùng đầy đủ tính năng ghép nối an toàn và đồng bộ đa chiều.

Bên cạnh kết quả đạt được, hệ thống vẫn còn vài điểm hạn chế thực tế cần tiếp tục cải tiến. Thiết bị hiện dùng một micro đơn lẻ thu đa hướng nên độ nhạy nhận dạng giảm và dễ lẫn tạp âm khi người nói đứng xa trên 2 mét hoặc trong phòng vang dội nhiều tiếng ồn. Tập khẩu lệnh xử lý ngoại tuyến tại chỗ mới giới hạn ở bốn lệnh cơ bản để giữ mô hình gọn nhẹ; cảm biến DHT11 có độ phân giải số nguyên và sai số ±2 độ C nên mới đáp ứng mức theo dõi dân dụng cơ bản; ngoài ra phần cứng công tắc và đèn mới dừng ở mạch thử nghiệm trên bàn kỹ thuật, chưa hoàn thiện vỏ hộp cách điện cho tải công suất thực tế.

Trong hướng phát triển tiếp theo, thiết bị trung tâm có thể mở rộng lên cụm hai hoặc bốn micro kết hợp thuật toán lọc khử vọng và định hướng nguồn âm để tăng tầm thu xa, nâng cấp cảm biến sang dòng độ chính xác cao hơn như SHT30 hoặc BME280, bổ sung cập nhật phần mềm từ xa qua mạng OTA cho các nút thiết bị và tích hợp thêm lớp tương thích chuẩn Matter trên chính nền mạng Thread Mesh sẵn có.

---

## 3.4. Kết luận chương 3

Sản phẩm hoàn thiện trong Chương 3 cho thấy sự tương thích thực tế của giải pháp kiến trúc đã thiết kế: thiết bị trung tâm và ba nút mạng Thread Mesh hoạt động ổn định trong môi trường sinh hoạt, giao diện cảm ứng tiếng Việt đồng bộ hai chiều với bảng điều khiển ThingsBoard Cloud và hai mô hình AI biên đáp ứng nhanh ngay cả khi ngắt kết nối Internet. Những hạn chế đã chỉ ra về thu âm đơn micro và sai số cảm biến là cơ sở cụ thể để tiếp tục nâng cấp thành thiết bị hoàn chỉnh hơn trong các giai đoạn nghiên cứu tiếp theo.

---

# TÀI LIỆU THAM KHẢO

1. ITU-T, *Recommendation Y.2060: Overview of the Internet of things*, International Telecommunication Union, 2012.

2. P. P. Ray, "A survey on Internet of Things architectures," *Journal of King Saud University - Computer and Information Sciences*, vol. 30, no. 3, pp. 291–319, 2018.

3. P. Warden and D. Situnayake, *TinyML: Machine Learning with TensorFlow Lite on Arduino and Ultra-Low-Power Microcontrollers*, O'Reilly Media, 2019.

4. B. Jacob et al., "Quantization and Training of Neural Networks for Efficient Integer-Arithmetic-Only Inference," in *Proc. IEEE/CVF Conference on Computer Vision and Pattern Recognition (CVPR)*, 2018.

5. Edge Impulse Inc., *EON Compiler & Audio MFCC Documentation*. Truy cập tại: https://docs.edgeimpulse.com/docs/edge-impulse-studio/deployment/eon-compiler

6. Espressif Systems, *ESP32-S3, ESP32-H2 & ESP32-C6 Series Datasheets and Technical Reference Manuals*, Espressif Systems, 2024.

7. Espressif Systems, *ESP-SR Speech Recognition Framework Documentation (AFE, WakeNet, MultiNet)*. Truy cập tại: https://docs.espressif.com/projects/esp-sr/en/latest/

8. A. V. Oppenheim and R. W. Schafer, *Discrete-Time Signal Processing*, 3rd ed., Prentice Hall, 2009.

9. Y. Zhang, N. Suda, L. Lai, and V. Chandra, "Hello Edge: Keyword Spotting on Microcontrollers," *arXiv preprint arXiv:1711.07128*, 2017.

10. S. Davis and P. Mermelstein, "Comparison of parametric representations for monosyllabic word recognition in continuously spoken sentences," *IEEE Transactions on Acoustics, Speech, and Signal Processing*, vol. 28, no. 4, pp. 357–366, 1980.

11. R. Fielding, M. Nottingham, and J. Reschke, *RFC 9110: HTTP Semantics*, Internet Engineering Task Force (IETF), 2022.

12. OASIS Standard, *MQTT Version 5.0 / Version 3.1.1*, OASIS Open. Truy cập tại: https://docs.oasis-open.org/mqtt/mqtt/v5.0/mqtt-v5.0.html

13. I. Fette and A. Melnikov, *RFC 6455: The WebSocket Protocol*, Internet Engineering Task Force (IETF), 2011.

14. Google AI for Developers, *Multimodal Live API (BidiGenerateContent) & Function Calling Documentation*. Truy cập tại: https://ai.google.dev/api/live

15. ThingsBoard Inc., *ThingsBoard Platform Architecture, MQTT API & RPC Guide*. Truy cập tại: https://thingsboard.io/docs/reference/architecture/

16. Google Cloud, *Dialogflow ES Intents & Entity Extraction Overview*. Truy cập tại: https://cloud.google.com/dialogflow/es/docs/intents-overview

17. TDK InvenSense, *INMP441 Omnidirectional Microphone with Bottom Port and I2S Digital Output Datasheet*, 2014.

18. Analog Devices / Maxim Integrated, *MAX98357A/MAX98357B Tiny, Low-Cost, PCM Class D Amplifier Datasheet*, 2019.

19. LVGL LLC, *LVGL v8.3 Official Documentation*. Truy cập tại: https://docs.lvgl.io/8.3/

20. Thread Group & Google OpenThread, *Thread Specification Overview, OpenThread Primer & Border Router Documentation*. Truy cập tại: https://openthread.io/

21. IEEE Computer Society, *IEEE Std 802.15.4-2015: IEEE Standard for Low-Rate Wireless Networks*, IEEE, 2016.

22. G. Montenegro, N. Kushalnagar, J. Hui, and D. Culler, *RFC 4944 & RFC 6282: Transmission and Compression of IPv6 Packets over IEEE 802.15.4 Networks*, IETF, 2007–2011.

23. Z. Shelby, K. Hartke, and C. Bormann, *RFC 7252: The Constrained Application Protocol (CoAP)*, Internet Engineering Task Force (IETF), 2014.

24. Sitronix Technology Corp., *ST7789V TFT Controller Datasheet*; Shenzhen XPTek, *XPT2046 Touch Screen Controller Datasheet*; Aosong Electronics, *DHT11 Humidity & Temperature Sensor Datasheet*.
