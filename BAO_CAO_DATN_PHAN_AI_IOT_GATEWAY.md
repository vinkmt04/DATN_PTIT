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
| LVGL | Light and Versatile Graphics Library | Thư viện đồ họa nhúng mã nguồn mở cho màn hình điều khiển |
| MEMS | Micro-Electro-Mechanical Systems | Hệ thống vi cơ điện tử dùng chế tạo cảm biến và micro số |
| MFCC | Mel-Frequency Cepstral Coefficients | Hệ số cepstral theo thang tần số Mel dùng làm đặc trưng tiếng nói |
| ML-EID | Mesh-Local Endpoint Identifier | Địa chỉ IPv6 định danh cố định của nút đầu cuối trong mạng Thread |
| MQTT | Message Queuing Telemetry Transport | Giao thức truyền tin theo mô hình xuất bản và đăng ký cho IoT |
| NVS | Non-Volatile Storage | Vùng nhớ lưu trữ cấu hình và trạng thái bền vững khi mất điện |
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

Hệ thống Internet vạn vật (Internet of Things, IoT) là mô hình kết nối các thiết bị vật lý tích hợp cảm biến, thiết bị chấp hành và bộ xử lý nhúng qua hạ tầng mạng để thu thập dữ liệu môi trường, trao đổi thông tin và phối hợp điều khiển với mức can thiệp thủ công tối thiểu [1], [2]. Mục đích của hệ thống IoT là chuyển trạng thái của đối tượng vật lý thành dữ liệu số phục vụ giám sát từ xa, tự động hóa vận hành và lưu trữ lịch sử đo đạc thay cho các thao tác rời rạc tại chỗ.

Xét theo cấu trúc chức năng, một hệ thống IoT thường gồm bốn thành phần cơ bản [1], [2] như minh họa trong kiến trúc tham chiếu ở Hình 1.1:
- Thiết bị đo và điều khiển: trực tiếp thu nhận đại lượng vật lý từ cảm biến hoặc thực hiện đóng ngắt, thay đổi trạng thái trên tải tiêu thụ.
- Mạng kết nối: đảm nhận truyền dẫn bản tin giữa các nút thiết bị với điểm tập trung cục bộ hoặc máy chủ từ xa.
- Bộ phận xử lý dữ liệu: tiếp nhận, lưu trữ, lọc dữ liệu đo và ra quyết định điều khiển tại biên hoặc trên nền tảng đám mây.
- Lớp ứng dụng: cung cấp giao diện giám sát trực quan, cảnh báo sự kiện và công cụ điều khiển cho người dùng.

![Hình 1.1: Kiến trúc tham chiếu bốn thành phần của hệ thống IoT](report_assets/reference_images/Hinh_1.1_ref_IoT_Overview.png)

*Hình 1.1. Kiến trúc tham chiếu bốn thành phần của hệ thống IoT.*

*Nguồn: Wikimedia Commons.*

Trong quá trình vận hành, dữ liệu được cảm biến thu thập tại điểm đo, đóng gói thành bản tin số rồi truyền qua mạng kết nối về bộ phận xử lý ở biên hoặc trên máy chủ. Tại đây, dữ liệu được kiểm tra, lưu trữ và đối chiếu với ngưỡng vận hành hoặc quy tắc điều khiển; khi cần tác động lên tải thực tế, hệ thống phát yêu cầu điều khiển qua đường truyền xuống thiết bị chấp hành và nhận xác nhận trạng thái. Để chu trình khép kín này hoạt động ổn định, hệ thống IoT phải đáp ứng các yêu cầu chung về tính liên thông kết nối, độ tin cậy truyền nhận, khả năng định danh và quản lý thiết bị theo vòng đời, cũng như cơ chế bảo vệ dữ liệu và quyền truy cập trong quá trình truyền tải [1].

Nhà thông minh là một ví dụ ứng dụng tiêu biểu của hệ thống IoT, nơi các cảm biến môi trường, công tắc, đèn chiếu sáng và bộ điều khiển trung tâm phối hợp phục vụ sinh hoạt gia đình như minh họa ở Hình 1.2. Trong không gian nhiều phòng có tường ngăn cách, việc lựa chọn công nghệ mạng cục bộ cần xét đồng thời lưu lượng dữ liệu, nguồn cấp năng lượng, phạm vi phủ sóng và nhu cầu chuyển tiếp bản tin. Với các nút truyền dữ liệu dung lượng lớn hoặc có nguồn lưới ổn định như thiết bị trung tâm hay camera, Wi-Fi đáp ứng tốt băng thông cao khi vùng phủ sóng đến được bộ định tuyến. Ngược lại, đối với số lượng lớn cảm biến và thiết bị chấp hành đặt rải rác ở vị trí khuất, lưu lượng bản tin ngắn và có thể dùng nguồn pin hoặc cần chuyển tiếp giữa các nút, kết nối hình sao phụ thuộc một điểm phát đơn lẻ dễ gặp hạn chế về tầm phủ và tiêu thụ năng lượng. Điều này dẫn tới nhu cầu sử dụng mạng lưới không dây công suất thấp có khả năng chuyển tiếp đa chặng như mạng Thread trình bày ở mục 1.1.2.

![Hình 1.2: Ví dụ mô hình kết nối thiết bị trong nhà thông minh](report_assets/reference_images/Hinh_1.2_ref_Smart_Home.jpg)

*Hình 1.2. Ví dụ mô hình kết nối thiết bị trong nhà thông minh.*

### 1.1.2. Tổng quan về mạng Thread Mesh

Thread là giao thức mạng lưới không dây công suất thấp sử dụng địa chỉ IPv6 trực tiếp tới từng thiết bị, chạy trên nền lớp vật lý và lớp liên kết dữ liệu chuẩn IEEE 802.15.4 ở băng tần 2,4 GHz với tốc độ danh định 250 kbps [19], [20]. Ưu điểm lớn của Thread so với các công nghệ mạng cảm biến truyền thống là tích hợp chuẩn IPv6 ngay trong mạng nội bộ mà không cần bộ chuyển đổi giao thức phức tạp ở tầng ứng dụng, nhờ vậy các nút thiết bị dễ dàng trao đổi dữ liệu thống nhất với hệ thống mạng gia đình và Internet.

Các nút trong mạng Thread đảm nhiệm vai trò khác nhau theo nhiệm vụ truyền tin [19]:
- Router: chuyển tiếp bản tin đa chặng và duy trì kết nối cho các thiết bị đầu cuối lân cận.
- Leader: thiết bị dẫn đầu được bầu chọn trong mỗi phân vùng mạng để quản lý thông tin cấu hình và phân bổ định tuyến của phân vùng đó.
- FTD (Full Thread Device): thiết bị đầy đủ chức năng có khả năng đảm nhận vai trò chuyển tiếp hoặc Leader tùy theo trạng thái mạng.
- Bộ định tuyến biên (Border Router): cầu nối chuyển tiếp lưu lượng IPv6 giữa mạng Thread Mesh và mạng Wi-Fi hoặc Ethernet bên ngoài.
- Commissioner: vai trò thực hiện xác thực và cấp phép gia nhập cho nút mới vào mạng Thread, có thể tích hợp trực tiếp trên bộ định tuyến biên.

![Hình 1.3: Vai trò và phân loại thiết bị trong mạng Thread Mesh](report_assets/reference_images/Hinh_1.3_ref_OpenThread_Roles.png)

*Hình 1.3. Vai trò và phân loại thiết bị trong mạng Thread Mesh.*

*Nguồn: OpenThread.*

Khi đường truyền vô tuyến bị gián đoạn tạm thời hoặc một nút trung gian mất điện khiến mạng bị chia cắt thành hai vùng tách rời, giao thức Thread cho phép mỗi phân vùng tự bầu chọn lại thiết bị dẫn đầu để duy trì hoạt động nội bộ, sau đó tự động hợp nhất lại thành một mạng thống nhất khi kết nối phục hồi [19].

![Hình 1.4: Cơ chế chia tách và tự phục hồi phân vùng mạng Thread](report_assets/reference_images/Hinh_1.4_ref_OpenThread_Partitions.png)

*Hình 1.4. Cơ chế chia tách và tự phục hồi phân vùng mạng Thread.*

*Nguồn: OpenThread.*

Thread phù hợp với bản tin điều khiển và số đo dung lượng nhỏ nhờ liên kết công suất thấp và khả năng chuyển tiếp nhiều chặng. Giới hạn tốc độ và kích thước khung làm giao thức này ít phù hợp với dữ liệu âm thanh hoặc hình ảnh liên tục. Khi có nhiều chặng, mất gói và truyền lại còn làm thay đổi thời gian đáp ứng. Bảng 1.1 đối chiếu các đặc tính cơ bản giữa Wi-Fi và Thread Mesh trong ứng dụng nhà thông minh.

Bảng 1.1. Đối chiếu đặc tính kỹ thuật giữa mạng Wi-Fi và mạng Thread Mesh.

| Tiêu chí so sánh | Wi-Fi (IEEE 802.11) | Thread Mesh (IEEE 802.15.4) |
| :--- | :--- | :--- |
| Chuẩn lớp vật lý | IEEE 802.11 b/g/n/ac/ax | IEEE 802.15.4 [20] |
| Băng tần hoạt động | 2,4 GHz và 5 GHz | 2,4 GHz |
| Tốc độ danh định | Hàng chục đến hàng trăm Mbps | 250 kbps [19] |
| Cấu trúc mạng | Hình sao qua điểm truy cập trung tâm | Lưới đa chặng tự phục hồi |
| Mức tiêu thụ năng lượng | Trung bình đến cao, cần nguồn ổn định | Thấp, phù hợp nút nguồn pin hoặc nhúng gọn |
| Vai trò trong nhà thông minh | Kết nối Gateway với Internet, truyền thoại và dịch vụ đám mây | Kết nối các nút công tắc, đèn và cảm biến trong nhà |

---

## 1.2. Trí tuệ nhân tạo tại biên và đám mây

### 1.2.1. Trí tuệ nhân tạo tại biên

Trong cách xử lý tập trung, dữ liệu đầu vào được truyền đến máy chủ để phân tích và kết quả được gửi về thiết bị. Cách tổ chức này thuận lợi khi cần tài nguyên tính toán lớn, nhưng thời gian phản hồi và khả năng sử dụng dịch vụ phụ thuộc đường truyền. Khi mất Internet, những chức năng phải gọi máy chủ sẽ bị gián đoạn; chức năng đã được triển khai cục bộ vẫn có thể tiếp tục. Trí tuệ nhân tạo tại biên đưa mô hình đã huấn luyện đến gần nguồn dữ liệu để giảm sự phụ thuộc đó.

Vị trí thực hiện suy luận tại biên có thể đặt trực tiếp trên thiết bị đầu cuối, trên bộ điều khiển trung tâm Gateway hoặc trên máy tính cục bộ đặt gần nguồn phát sinh dữ liệu, như minh họa ở Hình 1.5. Về vòng đời phát triển, cần phân biệt rõ giai đoạn huấn luyện và giai đoạn triển khai suy luận: việc huấn luyện đòi hỏi tập dữ liệu lớn và năng lực tính toán mạnh nên thường thực hiện trên máy chủ hoặc nền tảng đám mây, sau đó mô hình thu được mới được xuất sang thiết bị biên để thực hiện suy luận trực tiếp trên dữ liệu mới.

![Hình 1.5: Vị trí triển khai suy luận AI tại biên trên thiết bị đầu cuối và máy chủ biên kết nối đám mây](report_assets/reference_images/Hinh_1.5_ref_Edge_AI.png)

*Hình 1.5. Vị trí triển khai suy luận AI tại biên trên thiết bị đầu cuối và máy chủ biên kết nối đám mây.*

Việc xử lý cục bộ tại biên giúp giảm lưu lượng truyền tải liên tục lên mạng bên ngoài, rút ngắn độ trễ phản hồi cho các tác vụ thời gian thực và duy trì được chức năng cốt lõi ngay cả khi đường Internet gián đoạn. Tuy nhiên, triển khai tại biên cũng gặp các giới hạn rõ rệt về năng lực tính toán, dung lượng bộ nhớ, ngân sách năng lượng, phạm vi bài toán nhận dạng thường bị giới hạn trong tập nhãn cố định và sự bất tiện khi cần cập nhật lại mô hình hàng loạt.

Trên phân khúc vi điều khiển nhỏ gọn không có bộ xử lý đồ họa rời, nhánh học máy kích thước siêu nhỏ TinyML là trường hợp triển khai AI tại biên trong giới hạn tài nguyên rất chật hẹp, thường chỉ có vài trăm kilobyte SRAM nội và vài megabyte bộ nhớ Flash [3]. Để đáp ứng ràng buộc này, mô hình sau huấn luyện thường được tinh gọn bằng các bước như cắt tỉa trọng số ít ảnh hưởng, lượng tử hóa tuyến tính từ số thực 32 bit sang số nguyên 8 bit (INT8) theo biểu thức ánh xạ chuẩn [4] và biên dịch tĩnh thành mã máy (Hình 1.6):

$$r = S(q - Z)$$

trong đó $r$ là giá trị thực gốc, $q$ là giá trị nguyên 8 bit sau lượng tử hóa, $S$ là hệ số tỷ lệ dương và $Z$ là điểm không lượng tử hóa. Chi tiết lựa chọn kiến trúc và tham số tối ưu cho hệ thống sẽ được trình bày ở Chương 2.

![Hình 1.6: Các kỹ thuật tối ưu và nén mạng nơ-ron cho thiết bị biên](report_assets/reference_images/Hinh_1.6_ref_NN_Compression_Quantization.png)

*Hình 1.6. Các kỹ thuật tối ưu và nén mạng nơ-ron cho thiết bị biên.*

*Nguồn: Wikimedia Commons.*

### 1.2.2. Trí tuệ nhân tạo đám mây

Trí tuệ nhân tạo đám mây là mô hình triển khai các mô hình học sâu và mô hình nền tảng quy mô lớn trên cụm máy chủ tập trung có năng lực tính toán và lưu trữ cao, cung cấp năng lực suy luận cho thiết bị khách qua mạng Internet. Hướng tiếp cận này phục vụ hiệu quả các nhóm ứng dụng cần hiểu ngữ cảnh rộng và xử lý đa phương thức như nhận dạng và tổng hợp tiếng nói tự do, hiểu ngôn ngữ tự nhiên, thị giác máy tính phức tạp hay suy luận hội thoại nhiều lượt [14].

Ưu điểm chính của trí tuệ nhân tạo đám mây là khai thác được hạ tầng tính toán mạnh mẽ, dễ mở rộng dung lượng phục vụ và cập nhật mô hình tập trung mà không bị bó hẹp bởi bộ nhớ thiết bị nhúng. Đổi lại, mô hình này phụ thuộc trực tiếp vào độ ổn định của kết nối Internet, phát sinh độ trễ truyền mạng biến thiên theo tải hệ thống, tốn chi phí vận hành theo lưu lượng sử dụng và đặt ra yêu cầu kiểm soát dữ liệu âm thanh hoặc ngữ cảnh khi đưa ra khỏi mạng cục bộ.

Trong các hệ thống IoT hiện đại, ứng dụng nhúng không tự lưu trữ hay vận hành mô hình lớn mà giao tiếp với dịch vụ đám mây thông qua giao diện lập trình ứng dụng API. Các API âm thanh thời gian thực cho phép thiết bị gửi tiếng nói của người dùng, duy trì ngữ cảnh xuyên suốt các lượt hỏi đáp kế tiếp và nhận giọng nói phản hồi trong cùng một phiên làm việc [14]. Với bài toán điều khiển, thiết bị khai báo trước tập chức năng được phép thực thi; khi phân tích đúng ý định từ câu nói tự nhiên, dịch vụ đám mây trả về yêu cầu gọi hàm kèm tham số tương ứng để ứng dụng tại chỗ thực hiện trên phần cứng và phản hồi kết quả trở lại cho dịch vụ tổng hợp câu trả lời, như minh họa ở Hình 1.7.

![Hình 1.7: Quy trình tương tác qua API và gọi hàm điều khiển với dịch vụ AI đám mây](report_assets/reference_images/Hinh_1.7_ref_Google_Function_Calling.png)

*Hình 1.7. Quy trình tương tác qua API và gọi hàm điều khiển với dịch vụ AI đám mây.*

*Nguồn: Google Developers.*

### 1.2.3. Kết hợp trí tuệ nhân tạo tại biên và đám mây

Từ phân tích hai hướng tiếp cận trên, có thể thấy trí tuệ nhân tạo tại biên và trí tuệ nhân tạo đám mây bổ trợ cho nhau theo nguyên tắc phân tầng xử lý. Việc lựa chọn đặt một tác vụ ở biên hay đưa lên đám mây cần cân nhắc đồng thời độ nhạy về độ trễ, yêu cầu duy trì hoạt động khi mất Internet, giới hạn băng thông và chi phí truyền dữ liệu, mức độ phức tạp ngữ nghĩa của đầu vào, cũng như tài nguyên tính toán và bộ nhớ khả dụng của thiết bị cục bộ.

![Hình 1.8: Mô hình phân tầng kết hợp xử lý tại biên và đám mây](report_assets/reference_images/Hinh_1.8_ref_Edge_Cloud_Paradigm.png)

*Hình 1.8. Mô hình phân tầng kết hợp xử lý tại biên và đám mây.*

*Nguồn: Wikimedia Commons.*

Trong mô hình kết hợp ở Hình 1.8, lớp biên nằm gần nguồn phát sinh dữ liệu đảm nhận sàng lọc tín hiệu, phát hiện sự kiện khởi phát và xử lý các tác vụ có cấu trúc xác định trước mà không cần kết nối mạng ngoài; lớp đám mây chỉ được kích hoạt theo phiên khi cần suy luận ngôn ngữ tự nhiên phức tạp hoặc tổng hợp phản hồi linh hoạt. Bảng 1.2 tổng hợp so sánh ba mô hình triển khai trên.

Bảng 1.2. Đối chiếu mô hình trí tuệ nhân tạo tại biên, đám mây và kết hợp.

| Tiêu chí so sánh | AI tại biên | AI đám mây | Kết hợp biên và đám mây |
| :--- | :--- | :--- | :--- |
| Vị trí thực hiện suy luận | Trên thiết bị đầu cuối, Gateway hoặc máy tính cục bộ | Trên cụm máy chủ đám mây tập trung | Phân tầng: lọc và nhận dạng đóng tại biên, suy luận mở trên đám mây |
| Độ trễ phản hồi | Thấp, ổn định do không qua Internet | Biến thiên theo đường truyền và tải máy chủ | Tối ưu cho từng loại yêu cầu |
| Vận hành khi mất Internet | Duy trì các chức năng đã triển khai cục bộ | Gián đoạn hoàn toàn | Duy trì nhận dạng và điều khiển cục bộ |
| Phạm vi xử lý ngữ nghĩa | Tập nhãn và khẩu lệnh xác định trước | Ngôn ngữ tự nhiên mở, đối thoại nhiều lượt | Bao phủ cả lệnh nhanh lẫn hội thoại mở |
| Yêu cầu tài nguyên thiết bị | Rất chặt chẽ về SRAM, Flash và CPU | Nhẹ phía suy luận, tập trung đệm truyền mạng | Cân bằng theo ngân sách bộ nhớ và băng thông |

---

## 1.3. Bài toán nhận dạng và điều khiển bằng giọng nói

### 1.3.1. Thu nhận và xử lý tín hiệu âm thanh

Giọng nói là một phương thức tương tác phù hợp với nhà thông minh vì cho phép người dùng ra lệnh từ xa mà không cần thao tác tay trên công tắc hay điện thoại. Tuy nhiên, khác với điều kiện phòng thu tiêu chuẩn, tín hiệu thu từ micro gắn trên thiết bị gia dụng luôn chịu nhiều nguồn nhiễu phức tạp trong không gian sống như tiếng ồn ổn định từ quạt máy, điều hòa không khí, tiếng nói chuyện xung quanh, hiện tượng phản xạ dội âm qua tường phòng, các xung tiếng ồn va chạm đột ngột và thành phần dịch điện áp một chiều tần số rất thấp phát sinh từ đặc tính phần cứng mạch thu âm.

Để giảm ảnh hưởng của nhiễu trước khi tín hiệu đi vào khối suy luận hoặc được gửi qua mạng, hệ thống xử lý âm thanh nhúng sử dụng chuỗi tiền xử lý tín hiệu âm thanh để giảm ảnh hưởng của nhiễu và xác định khoảng có tiếng nói.

![Hình 1.9: Đường ống tiền xử lý tín hiệu âm thanh Audio Front-End](report_assets/reference_images/Hinh_1.9_ref_ESP_SR_AFE_Pipeline.png)

*Hình 1.9. Đường ống tiền xử lý tín hiệu âm thanh Audio Front-End.*

*Nguồn: Espressif Systems.*

Tại ngõ vào phần cứng, âm thanh từ micro MEMS kỹ thuật số được truyền trực tiếp về vi điều khiển qua chuẩn giao tiếp nối tiếp âm thanh số I2S gồm đường xung nhịp bit, đường chọn kênh trái phải và đường dữ liệu. Việc số hóa được thực hiện trong micro, nhờ đó giảm yêu cầu xử lý đường tín hiệu tương tự trên bo mạch. Chất lượng thu vẫn phụ thuộc micro, nguồn cấp, cách bố trí và tần số lấy mẫu của ứng dụng.

![Hình 1.10: Giản đồ định thời đường truyền âm thanh số chuẩn I2S](report_assets/reference_images/Hinh_1.10_ref_I2S_Timing.png)

*Hình 1.10. Giản đồ định thời đường truyền âm thanh số chuẩn I2S.*

*Nguồn: Wikimedia Commons.*

Sau lấy mẫu, tín hiệu có thể được lọc thông cao để giảm thành phần một chiều và tiếng ù thấp. Thuật toán giảm nhiễu xử lý thành phần nền, còn VAD xác định các khoảng có khả năng chứa tiếng nói bằng đặc trưng của từng khung ngắn. Quyết định này luôn có khả năng sai khi tiếng nền giống tiếng nói hoặc khi người dùng nói nhỏ. Pre-roll lưu đoạn âm thanh ngay trước thời điểm xác nhận bắt đầu câu để giảm mất âm đầu do chờ quyết định. Độ dài khung và thời gian xác nhận cần đánh đổi giữa phản ứng nhanh và khả năng hạn chế kích hoạt nhầm.

### 1.3.2. Nhận dạng từ khóa và khẩu lệnh

Bài toán nhận dạng từ khóa KWS trên vi điều khiển nhằm phát hiện nhanh và chính xác một tập cụm từ mục tiêu đóng trong tín hiệu âm thanh [9]. Cần phân biệt hai nhánh ứng dụng gồm phát hiện từ khóa đánh thức và nhận dạng khẩu lệnh điều khiển. Bộ phát hiện từ khóa đánh thức nhận đầu vào là luồng âm thanh liên tục để xuất tín hiệu kích hoạt nhị phân hoặc xác suất xuất hiện từ khóa mở phiên, trong khi bộ nhận dạng khẩu lệnh nhận đoạn âm thanh ngắn sau thời điểm kích hoạt hoặc phát hiện tiếng nói để phân loại vào một trong các nhãn lệnh điều khiển hoặc trạng thái không hợp lệ.

Về nguyên lý xử lý, dữ liệu âm thanh được cắt theo cửa sổ thời gian cố định và trượt tiến theo bước nhảy ngắn vài trăm mili giây đối với chế độ quét liên tục, hoặc căn chỉnh theo đoạn tiếng nói đã tách đối với chế độ nhận dạng theo lượt. Mỗi cửa sổ tín hiệu đi qua khâu trích xuất đặc trưng phổ âm học rồi đưa vào mô hình phân loại gọn nhẹ để tính điểm tin cậy cho từng lớp [9]. Quyết định đầu ra chỉ được xác nhận khi điểm tin cậy của lớp mục tiêu vượt qua ngưỡng quy định và thỏa mãn điều kiện tách biệt so với lớp nền hoặc điều kiện lặp lại qua các cửa sổ liên tiếp, giúp hạn chế dao động nhất thời. Hình 1.11 và Hình 1.12 minh họa hai quy trình tham chiếu tiêu biểu cho nhận dạng từ khóa đánh thức và nhận dạng khẩu lệnh điều khiển [7].

![Hình 1.11: Minh họa nguyên lý nhận dạng từ khóa đánh thức theo cửa sổ trượt](report_assets/reference_images/Hinh_1.11_ref_WakeNet_Workflow.png)

*Hình 1.11. Minh họa nguyên lý nhận dạng từ khóa đánh thức theo cửa sổ trượt.*

*Nguồn: Espressif Systems.*

![Hình 1.12: Minh họa quy trình nhận dạng tập khẩu lệnh điều khiển tại chỗ](report_assets/reference_images/Hinh_1.12_ref_MultiNet_Workflow.png)

*Hình 1.12. Minh họa quy trình nhận dạng tập khẩu lệnh điều khiển tại chỗ.*

*Nguồn: Espressif Systems.*

Trong thực tế, dữ liệu huấn luyện cho KWS không chỉ gồm các mẫu phát âm đúng từ khóa hay khẩu lệnh mà cần bổ sung mẫu nhiễu nền môi trường, mẫu câu nói ngoài tập từ vựng và các mẫu từ gần âm có cấu trúc âm tiết tương tự từ khóa. Khi vận hành, mô hình thường đối mặt ba dạng lỗi chính gồm bỏ sót từ khóa hoặc khẩu lệnh hợp lệ, kích hoạt nhầm trước tiếng ồn hoặc lời nói thường ngày, và nhận nhầm giữa các lệnh trong tập đóng. Do đó, việc chọn ngưỡng quyết định và độ dài cửa sổ luôn là bài toán đánh đổi trực tiếp giữa độ nhạy phát hiện, độ trễ phản hồi và tỷ lệ kích hoạt nhầm theo điều kiện phòng thu thực tế.

### 1.3.3. Trích xuất đặc trưng âm học MFCC

Trong miền thời gian, tín hiệu sóng âm tiếng nói biến thiên nhanh với hàng chục nghìn mẫu số nguyên mỗi giây và phụ thuộc mạnh vào pha dao động tức thời, khiến việc đưa thẳng chuỗi mẫu thô vào mạng nơ-ron cỡ nhỏ trên vi điều khiển kém hiệu quả và dễ sai lệch theo đặc điểm micro hay nhiễu ngẫu nhiên. Vì vậy, trước khi đưa vào mô hình học sâu, tín hiệu âm thanh cần qua khâu trích xuất đặc trưng để chuyển từ dạng sóng một chiều dài sang biểu diễn gọn mang đúng đặc tính âm sắc và cấu trúc ngữ âm của giọng nói.

Phương pháp trích xuất hệ số MFCC là kỹ thuật chuẩn mực cho bài toán nhận dạng tiếng nói nhúng, dựa trên đặc tính phân giải tần số phi tuyến của tai người theo thang Mel [8], [10]. Quy trình biến đổi một cửa sổ âm thanh số thành ma trận đặc trưng MFCC gồm năm công đoạn nối tiếp như sau [5], [10]:
1. Nhấn trước tần số cao để cân bằng phổ năng lượng giữa phụ âm và nguyên âm:
   $$y[n] = x[n] - \alpha x[n-1]$$
   trong đó $x[n]$ là mẫu tín hiệu đầu vào, $y[n]$ là mẫu sau nhấn trước và $\alpha$ là hệ số nhấn trước.
2. Chia tín hiệu thành các khung ngắn chồng lấn và nhân hàm cửa sổ $w[n]$ nhằm giảm rò rỉ phổ tại biên khung:
   $$x_w[n] = x[n]\,w[n]$$
3. Biến đổi Fourier rời rạc nhanh (FFT) trên $N_{\text{FFT}}$ điểm và tính phổ công suất của từng khung:
   $$X[k] = \sum_{n=0}^{N_{\text{FFT}}-1} x_w[n] e^{-j\frac{2\pi}{N_{\text{FFT}}}kn}, \quad P[k] = \frac{1}{N_{\text{FFT}}}|X[k]|^2$$
4. Chuyển đổi tần số $f$ (Hz) sang thang Mel và tổng hợp năng lượng qua từng bộ lọc tam giác $H_m[k]$ trên ngân $M$ bộ lọc Mel:
   $$m(f) = 2595 \log_{10}\left(1 + \frac{f}{700}\right), \quad E_m = \sum_{k=0}^{N_{\text{FFT}}/2} P[k] H_m[k]$$
5. Lấy logarit tự nhiên năng lượng dải Mel và thực hiện biến đổi cosin rời rạc trực chuẩn DCT-II để thu các hệ số cepstral $c_i$ (tách đặc trưng bao phổ khỏi thành phần kích thích tuần hoàn):
   $$c_i = s_i \sum_{m=0}^{M-1} \ln(E_m) \cos\left(\frac{\pi i (m + 0{,}5)}{M}\right)$$
   với $s_0 = \sqrt{\frac{1}{4M}}$ khi $i = 0$ và $s_i = \sqrt{\frac{1}{2M}}$ khi $i \ge 1$ theo cài đặt chuẩn hóa trực chuẩn trong thư viện Edge Impulse SDK [5].

![Hình 1.13: Giao diện cấu hình khối MFCC trên Edge Impulse](report_assets/reference_images/Hinh_1.13_ref_EI_MFCC_Block.png)

*Hình 1.13. Giao diện cấu hình khối MFCC trên Edge Impulse.*

*Nguồn: Edge Impulse.*

Chuỗi xử lý âm thanh tại biên gồm tiền xử lý giảm nhiễu và tách tiếng nói, nhận dạng từ khóa đánh thức theo cửa sổ trượt cùng rút trích đặc trưng MFCC đáp ứng tốt các khẩu lệnh cố định với tốc độ nhanh và không cần kết nối mạng. Đối với các câu nói tiếng Việt tự do nhiều biến thể diễn đạt, yêu cầu điều chỉnh tham số phần trăm hoặc hỏi đáp thông số môi trường ngoài tập khẩu lệnh đóng, âm thanh của lượt tương tác có thể được gửi đến dịch vụ AI đám mây thông qua giao diện gọi hàm API đã phân tích ở mục 1.2.2 để suy luận ngữ nghĩa và phản hồi bằng giọng nói.

---

## 1.4. Giao thức truyền thông và nền tảng IoT Cloud

### 1.4.1. Giao thức truyền thông trong mạng Thread Mesh

Hoạt động trao đổi dữ liệu giữa thiết bị điều khiển trung tâm và các nút mạng trong nhà dựa trên bộ giao thức chuẩn của Thread Mesh [19]. Tại hai tầng dưới cùng, chuẩn IEEE 802.15.4 quy định truyền dẫn vô tuyến băng tần 2,4 GHz theo cơ chế lắng nghe tránh xung đột với kích thước khung truyền tối đa 127 byte để tiết kiệm năng lượng phát cho nút cuối [20]. Vì gói tin IPv6 chuẩn có phần tiêu đề lớn hơn nhiều khung vô tuyến ngắn này, lớp thích ứng 6LoWPAN thực hiện nén tiêu đề xuống vài byte và chia nhỏ gói tin khi cần thiết [21]. Ở tầng vận chuyển và ứng dụng nội bộ, giao thức CoAP vận hành gọn nhẹ trên nền UDP với tiêu đề tối thiểu 4 byte, hỗ trợ cả gói tin có xác nhận cho lệnh điều khiển cần độ tin cậy lẫn gói tin không cần xác nhận cho bản tin kiểm tra kết nối định kỳ [22].

Tại rìa mạng, bộ định tuyến biên OTBR đóng vai trò cầu nối chuyển tiếp lưu lượng giữa mạng không dây Thread Mesh với mạng Wi-Fi hoặc Ethernet bên ngoài. Khi bộ xử lý chính tách rời chip thu phát vô tuyến chuyên dụng, giao thức nối tiếp Spinel qua đường UART đảm nhận chuyển tiếp khung dữ liệu và lệnh quản lý giữa hai vi điều khiển.

![Hình 1.14: Kiến trúc bộ định tuyến biên kết nối mạng Thread và Wi-Fi](report_assets/reference_images/Hinh_1.14_ref_OTBR_Architecture.png)

*Hình 1.14. Kiến trúc bộ định tuyến biên kết nối mạng Thread và Wi-Fi.*

*Nguồn: OpenThread.*

Đồng thời, mạng Thread tổ chức rõ ba phạm vi định địa chỉ IPv6 gồm địa chỉ nội liên kết, địa chỉ nội lưới phục vụ giao tiếp xuyên suốt đa chặng trong toàn vùng Thread và địa chỉ định tuyến toàn cục kết nối qua bộ định tuyến biên. Với giao thức đăng ký dịch vụ đơn hướng SRP tích hợp tại bộ định tuyến biên, các nút mới gia nhập có thể tự công bố tên và địa chỉ IPv6 nội lưới lên hệ thống mà không phải phát quảng bá tràn mạng gây tốn băng thông.

![Hình 1.15: Phạm vi định địa chỉ IPv6 trong mạng Thread Mesh](report_assets/reference_images/Hinh_1.15_ref_OpenThread_Scopes.png)

*Hình 1.15. Phạm vi định địa chỉ IPv6 trong mạng Thread Mesh.*

*Nguồn: OpenThread.*

### 1.4.2. Các giao thức truyền thông trên nền TCP/IP

Trên phân đoạn mạng Wi-Fi và đường truyền Internet kết nối thiết bị trung tâm với máy chủ hoặc thiết bị người dùng, ba giao thức tầng ứng dụng phổ biến gồm HTTP/HTTPS, MQTT và WebSocket được sử dụng tùy theo mô hình trao đổi dữ liệu và yêu cầu thời gian thực.

#### a) Giao thức HTTP và HTTPS

HTTP vận hành theo mô hình yêu cầu và phản hồi giữa máy khách và máy chủ trên nền TCP, trong đó máy khách chủ động gửi yêu cầu chứa phương thức, đường dẫn tài nguyên và phần đầu thông tin để máy chủ xử lý rồi trả về mã trạng thái cùng nội dung đáp ứng [11], như minh họa ở Hình 1.16. HTTPS không phải là một giao thức tầng ứng dụng tách rời về ngữ nghĩa trao đổi mà là HTTP được bọc qua lớp bảo mật truyền tải TLS nhằm mã hóa nội dung, bảo đảm toàn vẹn gói tin và xác thực danh tính máy chủ. Các phiên bản HTTP hiện đại cho phép tái sử dụng kết nối TCP qua cơ chế giữ phiên, nhưng mỗi lượt trao đổi vẫn tuân theo cặp yêu cầu và phản hồi riêng biệt. Trong hệ thống IoT nhúng, HTTP/HTTPS phù hợp cho trang web cấu hình thiết bị cục bộ ở giai đoạn khởi tạo hoặc truyền tải tệp dữ liệu thu âm và tài nguyên theo từng phiên yêu cầu rõ ràng.

![Hình 1.16: Mô hình trao đổi yêu cầu và phản hồi giữa máy khách và máy chủ](report_assets/reference_images/Hinh_1.16_ref_HTTP_Client_Server.png)

*Hình 1.16. Mô hình trao đổi yêu cầu và phản hồi giữa máy khách và máy chủ.*

*Nguồn: Wikimedia Commons.*

#### b) Giao thức MQTT

MQTT vận hành theo mô hình xuất bản và đăng ký tin nhắn thông qua một máy chủ trung gian Broker, trong đó bên gửi xuất bản bản tin gắn với tên chủ đề còn bên nhận đăng ký theo dõi các chủ đề quan tâm [12]. Với phần đầu tối thiểu chỉ 2 byte, cơ chế gói giữ kết nối nhẹ và khả năng tách biệt trực tiếp giữa bên phát và bên nhận, MQTT có thể chạy trên TCP thuần trong mạng nội bộ hoặc qua TLS khi kết nối tới máy chủ đám mây. Nhờ chi phí tiêu đề thấp và hỗ trợ truyền thông bất đồng bộ hai chiều thông qua Broker, giao thức này đặc biệt phù hợp để gửi dữ liệu đo lường cảm biến định kỳ, cập nhật thuộc tính trạng thái thiết bị và tiếp nhận lệnh điều khiển từ xa trên nền tảng IoT Cloud (Hình 1.17).

![Hình 1.17: Mô hình xuất bản và đăng ký tin nhắn của giao thức MQTT](report_assets/reference_images/Hinh_1.17_ref_MQTT_PubSub.png)

*Hình 1.17. Mô hình xuất bản và đăng ký tin nhắn của giao thức MQTT.*

*Nguồn: Wikimedia Commons.*

#### c) Giao thức WebSocket

WebSocket khởi tạo bằng bước bắt tay nâng cấp từ HTTP trên một kết nối TCP duy nhất, sau đó chuyển sang kênh truyền khung dữ liệu song công toàn phần cho phép cả hai phía chủ động gửi và nhận liên tục theo thời gian thực mà không phải lặp lại tiêu đề yêu cầu cho từng gói tin [13] (Hình 1.18). Khi kết hợp thêm lớp bảo mật TLS để tạo thành phiên bản WebSocket bảo mật WSS, giao thức vẫn giữ nguyên đặc tính kênh song công ít trễ của WebSocket nhưng bổ sung mã hóa và xác thực đường truyền qua Internet. Do đó, WSS phù hợp cho việc truyền liên tục luồng âm thanh tiếng nói đi và nhận luồng âm thanh phản hồi từ dịch vụ trí tuệ nhân tạo đám mây. Bảng 1.3 tổng hợp đối chiếu các tiêu chí chính của bốn giao thức sử dụng trong hai phân đoạn mạng.

![Hình 1.18: Cơ chế thiết lập kết nối và truyền nhận hai chiều WebSocket](report_assets/reference_images/Hinh_1.18_ref_WebSocket_Handshake.png)

*Hình 1.18. Cơ chế thiết lập kết nối và truyền nhận hai chiều WebSocket.*

*Nguồn: Wikimedia Commons.*

Bảng 1.3. Tổng hợp so sánh các giao thức truyền thông chính sử dụng trong hệ thống IoT.

| Tiêu chí so sánh | CoAP (trên Thread Mesh) | HTTP / HTTPS | MQTT / MQTTS | WebSocket / WSS |
| :--- | :--- | :--- | :--- | :--- |
| Mô hình truyền thông | Yêu cầu / Đáp ứng | Yêu cầu / Đáp ứng | Xuất bản / Đăng ký qua Broker | Song công hai chiều liên tục |
| Giao vận và bảo mật | UDP / DTLS trên 6LoWPAN (IPv6) | TCP (HTTP) hoặc TCP / TLS (HTTPS) | TCP (MQTT) hoặc TCP / TLS (MQTTS) | TCP (WS) hoặc TCP / TLS (WSS) |
| Đơn vị trao đổi | Bản tin CoAP | Yêu cầu và phản hồi HTTP | Bản tin theo chủ đề | Khung dữ liệu WebSocket |
| Phù hợp luồng liên tục | Thấp, tối ưu bản tin ngắn | Thấp đến trung bình, chi phí tiêu đề lớn hơn | Trung bình, tối ưu bản tin trạng thái | Rất cao, truyền luồng thoại liên tục |
| Vai trò tiêu biểu | Điều khiển nút mạng nội bộ và đọc cảm biến | Trang cấu hình Wi-Fi cục bộ và tải tệp thu âm | Đồng bộ dữ liệu đo và điều khiển qua IoT Cloud | Truyền nhận âm thanh thời gian thực với AI đám mây |

### 1.4.3. Nền tảng IoT Cloud ThingsBoard

ThingsBoard là nền tảng IoT mã nguồn mở hỗ trợ quản lý thiết bị kết nối, lưu trữ dữ liệu chuỗi thời gian, thiết lập chuỗi luật xử lý sự kiện và thiết kế bảng điều khiển trực quan trên trình duyệt web [15]. Kiến trúc lõi của nền tảng gồm lớp truyền nhận giao thức, chuỗi luật xử lý, dịch vụ lõi và cơ sở dữ liệu lưu trữ.

![Hình 1.19: Kiến trúc xử lý dữ liệu và chuỗi luật của nền tảng ThingsBoard](report_assets/reference_images/Hinh_1.19_ref_ThingsBoard_Architecture.png)

*Hình 1.19. Kiến trúc xử lý dữ liệu và chuỗi luật của nền tảng ThingsBoard.*

*Nguồn: ThingsBoard.*

Trên giao diện giao thức MQTT của ThingsBoard, luồng dữ liệu thiết bị được phân chia thành ba nhóm rõ ràng: dữ liệu đo lường chuỗi thời gian phục vụ lưu trữ và vẽ đồ thị biến thiên môi trường. Thuộc tính thiết bị lưu thông số định danh hoặc cấu hình thiết bị. Và cơ chế gọi thủ tục từ xa RPC cho phép người dùng bấm nút hoặc kéo thanh trượt trên giao diện web để gửi lệnh qua lớp vận chuyển xuống thiết bị và nhận xác nhận trạng thái ngược lại. Qua đó, ThingsBoard đóng vai trò giao diện giám sát và điều khiển từ xa đồng bộ với các thiết bị trong nhà.

![Hình 1.20: Luồng thực thi lệnh gọi thủ tục từ xa RPC trên ThingsBoard](report_assets/reference_images/Hinh_1.20_ref_ThingsBoard_RPC.png)

*Hình 1.20. Luồng thực thi lệnh gọi thủ tục từ xa RPC trên ThingsBoard.*

*Nguồn: ThingsBoard.*

---

## 1.5. Kết luận chương 1

Qua phân tích các cơ sở lý thuyết ở Chương 1, bài toán xây dựng hệ thống điều khiển nhà thông minh bằng giọng nói đặt ra yêu cầu kết hợp chặt chẽ giữa mạng lưới không dây IPv6 công suất thấp Thread Mesh với mô hình xử lý AI phân tầng biên và đám mây. Trong đó, suy luận tại biên giải quyết bài toán tốc độ và tính sẵn sàng ngoại tuyến thông qua trích xuất đặc trưng MFCC và mạng nơ-ron lượng tử hóa, còn dịch vụ AI đám mây thông qua giao diện gọi hàm API mở rộng khả năng hiểu ngữ nghĩa tiếng Việt tự nhiên. Cùng với sự phân vai hợp lý giữa CoAP, HTTP, MQTT, WebSocket và nền tảng ThingsBoard, các nguyên lý nền tảng này định hình trực tiếp các quyết định lựa chọn phần cứng, quy hoạch mạng và thiết kế phần mềm ở Chương 2.

---
# CHƯƠNG 2: THIẾT KẾ VÀ PHƯƠNG PHÁP TRIỂN KHAI HỆ THỐNG

Chương 2 phân tích các bài toán thiết kế kỹ thuật và cơ sở lựa chọn giải pháp cho toàn hệ thống, từ kiến trúc chức năng, phần cứng, mạng lưới Thread Mesh đến phần mềm đa nhân, hai mô hình AI tại biên và giao diện đồng bộ đám mây. Trọng tâm của chương là làm rõ lý do đánh đổi giữa các phương án thiết kế để bảo đảm độ ổn định, tốc độ phản hồi và khả năng mở rộng thực tế.

## 2.1. Kiến trúc tổng thể hệ thống

### 2.1.1. Phân tích yêu cầu và sơ đồ khối hệ thống

Để đáp ứng đồng thời tốc độ phản hồi nhanh trong sinh hoạt hàng ngày, khả năng đối thoại tiếng Việt tự nhiên và độ ổn định kết nối cho các thiết bị phân tán trong nhà, thiết kế hệ thống cần giải quyết bốn bài toán kỹ thuật cốt lõi:
- Nhận dạng từ khóa đánh thức và xử lý các khẩu lệnh điều khiển cơ bản ngay tại chỗ không phụ thuộc kết nối Internet.
- Hiểu câu nói tiếng Việt tự nhiên đa dạng, điều chỉnh độ sáng theo tỷ lệ phần trăm và tra cứu thông số môi trường qua trí tuệ nhân tạo đám mây.
- Liên kết các thiết bị trong nhà theo mạng lưới không dây chuẩn IPv6 có khả năng tự tìm đường truyền thay thế và ghép nối an toàn.
- Cập nhật nhất quán trạng thái toàn hệ thống sau khi yêu cầu được xác nhận giữa giọng nói, màn hình cảm ứng tại chỗ, nút nhấn vật lý và nền tảng IoT Cloud.

Kiến trúc tổng thể được trình bày tại Hình 2.1.

![Hình 2.1: Sơ đồ khối kiến trúc tổng thể toàn hệ thống ở mức chức năng](report_assets/diagrams_png/Hinh_2.1_So_do_khoi_tong_the_he_thong.png)

*Hình 2.1. Sơ đồ khối kiến trúc tổng thể toàn hệ thống ở mức chức năng.*

Thiết bị điều khiển trung tâm đóng vai trò cầu nối hợp nhất toàn hệ thống với bốn khối thành phần chính: khối thu phát âm thanh tiếp nhận giọng nói và phát phản hồi, khối hiển thị và điều khiển màn hình cảm ứng phục vụ thao tác tại chỗ, khối xử lý trung tâm đảm nhận suy luận AI tại biên và điều phối logic, cùng khối thu phát vô tuyến chuyên trách giao tiếp với mạng lưới thiết bị trong nhà. Phía bên trái, khối mạng Thread Mesh quy tụ ba thiết bị đầu cuối đại diện gồm công tắc, đèn điều chỉnh độ sáng và cảm biến nhiệt độ, độ ẩm. Phía bên phải, khối dịch vụ đám mây tách thành hai kênh kết nối song song trên nền Wi-Fi: dịch vụ AI Cloud Gemini Live API giao tiếp hai chiều qua WebSocket để xử lý hội thoại mở rộng và nền tảng IoT Cloud ThingsBoard đồng bộ dữ liệu, trạng thái qua MQTT.

### 2.1.2. Luồng hoạt động của hệ thống

![Hình 2.2: Sơ đồ luồng hoạt động của toàn hệ thống](report_assets/diagrams_png/Hinh_2.2_Luong_hoat_dong_he_thong.png)

*Hình 2.2. Sơ đồ luồng hoạt động của toàn hệ thống.*

Luồng điều khiển gồm nhận dạng tại chỗ và xử lý yêu cầu qua dịch vụ đám mây. Cả hai cùng sử dụng bộ quản lý trạng thái để chuyển yêu cầu đến nút đích và cập nhật kết quả cho giao diện.

Tín hiệu tiếng nói được thu nhận và tiền xử lý trước khi xét từ khóa đánh thức và khẩu lệnh. Khẩu lệnh cục bộ hợp lệ được chuyển đến bộ điều phối để điều khiển nút qua mạng Thread. Khi cần xử lý câu nói ngoài tập lệnh, hệ thống sử dụng đường thoại đám mây nếu kết nối sẵn sàng. Việc chuẩn bị kết nối có thể diễn ra trong lúc đang nhận dạng tại chỗ, còn âm thanh được lưu tạm trước khi được phép truyền. Mở kết nối và truyền âm thanh là hai công việc riêng. Yêu cầu từ màn hình và ThingsBoard cũng đi qua bộ quản lý trạng thái, nơi theo dõi mức đặt, phản hồi của nút và giao dịch thất bại.

Đối với số đo môi trường, luồng bắt đầu ở nút cảm biến và đi về trung tâm theo chu kỳ. Người dùng có thể quan sát giá trị tại chỗ ngay cả khi dịch vụ trực tuyến chưa kết nối. Khi đường Internet phục hồi, trung tâm cập nhật lại dữ liệu phía máy chủ. Sự khác nhau giữa đường truyền cục bộ và trực tuyến cần được thể hiện trong trạng thái kết nối để người dùng biết chức năng nào còn sử dụng được.

### 2.1.3. Kiến trúc mạng Thread Mesh

![Hình 2.3: Sơ đồ kiến trúc mạng Thread Mesh và vai trò các nút](report_assets/diagrams_png/Hinh_2.3_Kien_truc_mang_Thread_Mesh.png)

*Hình 2.3. Sơ đồ kiến trúc mạng Thread Mesh và vai trò các nút.*

Mạng cục bộ trong hệ thống được tổ chức theo cấu trúc lưới không dây giữa bộ điều khiển trung tâm và ba nhóm nút chức năng đại diện cho các thiết bị trong nhà, như minh họa ở Hình 2.3. Thiết bị trung tâm đóng vai trò điều phối yêu cầu từ người dùng và tập hợp trạng thái toàn mạng, trong khi ba nhóm nút đảm nhận chức năng ứng dụng riêng biệt gồm nút công tắc đóng ngắt tải điện, nút đèn điều chỉnh độ sáng và nút cảm biến đo nhiệt độ, độ ẩm môi trường. Về phân tách phạm vi kết nối, mạng Thread Mesh chỉ đảm nhận trao đổi bản tin điều khiển và số đo công suất thấp giữa các nút trong nhà; việc kết nối với mạng nội bộ gia đình và các dịch vụ trên Internet đi qua phân đoạn Wi-Fi của thiết bị trung tâm.

Trong không gian nhiều phòng có tường ngăn cách, đường truyền giữa thiết bị trung tâm và từng nút có thể đi trực tiếp một chặng khi chất lượng tín hiệu tốt hoặc chuyển tiếp đa chặng qua các nút có năng lực định tuyến khi gặp suy hao hoặc vật cản. Khi một liên kết trung gian suy giảm, giao thức lưới tự động chuyển sang tuyến dự phòng khả dụng mà không làm thay đổi cách phần mềm ứng dụng gọi tới từng nút. Cần phân biệt rõ hai lớp vai trò trong kiến trúc này: ở lớp mạng, một số nút có thể tham gia chuyển tiếp gói tin cho nút khác theo trạng thái liên kết vô tuyến; ở lớp ứng dụng, mỗi nút chỉ thực thi chức năng tải hoặc đo lường của riêng mình, còn bộ điều khiển trung tâm giữ nhiệm vụ quản lý danh sách thiết bị, ghép cặp và đồng bộ trạng thái.

Hai chiều trao đổi dữ liệu trên mạng đặt ra yêu cầu xử lý khác nhau. Luồng điều khiển đi từ trung tâm xuống nút công tắc hoặc nút đèn đòi hỏi gói tin có xác nhận phản hồi nhằm khẳng định thao tác đóng ngắt hay thay đổi mức sáng đã được nút tiếp nhận. Ngược lại, luồng số đo từ nút cảm biến gửi về trung tâm theo chu kỳ được gắn kèm mốc thời gian cập nhật để phần mềm nhận biết dữ liệu còn hợp lệ hay đã quá hạn. Khi đường truyền Internet hoặc kết nối tới dịch vụ đám mây bị gián đoạn, mạng Thread Mesh cùng các tác vụ điều khiển tại chỗ vẫn vận hành bình thường giữa thiết bị trung tâm và các nút; trường hợp một nút đơn lẻ mất nguồn hoặc rời vùng phủ, hệ thống cô lập trạng thái mất liên lạc của nút đó trong khi các nút còn kết nối vẫn tiếp tục phục vụ. Các lựa chọn cụ thể về tách phần cứng vô tuyến, định địa chỉ và giám sát trực tuyến được trình bày chi tiết ở mục 2.2.3.

---

## 2.2. Giải pháp phần cứng và thiết kế mạng Thread Mesh

### 2.2.1. Thiết bị điều khiển trung tâm

Thiết bị trung tâm phải nhận dạng tiếng nói, truyền nhận âm thanh qua Wi-Fi, cập nhật giao diện và duy trì liên lạc với các nút Thread. Các công việc này cạnh tranh tài nguyên xử lý và có tốc độ phát sinh dữ liệu khác nhau. Thiết kế lựa chọn một bộ xử lý chính kết hợp mạch thu phát Thread riêng. Phương án tăng số linh kiện và cần đường truyền nối tiếp giữa hai bộ xử lý, nhưng cho phép phân công rõ phần xử lý ứng dụng và phần thu phát vô tuyến.

Hai đường vô tuyến riêng giảm phụ thuộc vào cơ chế chia sẻ một bộ thu phát. Cả Wi-Fi và Thread vẫn hoạt động trong băng tần 2,4 GHz, nên vị trí ăng-ten, kênh sử dụng và điều kiện nhiễu vẫn ảnh hưởng đến chất lượng truyền. Khả năng vận hành đồng thời cần được kiểm tra khi truyền thoại và gửi lệnh đến nút trong cùng thời gian.

Ở khối xử lý chính, hệ thống lựa chọn vi điều khiển ESP32-S3 phiên bản N16R8 tích hợp hai nhân Xtensa LX7 xung nhịp tối đa 240 MHz, bộ nhớ Flash 16 MB và bộ nhớ ngoài Octal PSRAM 8 MB giao tiếp tám đường dữ liệu. Đặc điểm quan trọng của dòng chip này là trang bị tập lệnh vectơ SIMD 128 bit giúp tăng tốc đáng kể phép nhân tích lũy số nguyên 8 bit cho mạng nơ-ron nhúng, kết hợp bộ điều khiển DMA đa kênh cho âm thanh và màn hình cùng dung lượng Octal PSRAM đủ rộng để chứa các bộ đệm thoại và bộ nhớ đồ họa lớn mà SRAM nội không đáp ứng nổi.

![Hình 2.4: Bo mạch phát triển ESP32-S3](report_assets/reference_images/Hinh_2.4_ESP32_S3_DevKitC_1.png)

*Hình 2.4. Bo mạch phát triển ESP32-S3.*

*Nguồn: Espressif Systems.*

ESP32-H2 cung cấp phần vô tuyến IEEE 802.15.4 mà bộ xử lý chính cần để liên lạc với Thread. RCP trao đổi khung Spinel qua UART với tốc độ cấu hình 460 800 bit/s. Việc tách này cho phép phần ứng dụng tập trung vào tiếng nói và giao diện, đổi lại phải theo dõi lỗi kết nối giữa hai bo. Khi RCP chưa sẵn sàng, trung tâm cần báo rõ tình trạng mạng Thread để tránh nhầm việc nhận đúng câu nói với việc đã điều khiển được nút.

![Hình 2.5: Bo mạch thu phát vô tuyến Thread ESP32-H2](report_assets/reference_images/Hinh_2.5_ESP32_H2_DevKit.png)

*Hình 2.5. Bo mạch thu phát vô tuyến Thread ESP32-H2.*

Với khối thu phát âm thanh tại chỗ, hệ thống từ bỏ giải pháp micro điện dung tương tự dùng bộ chuyển đổi ADC truyền thống do rất dễ nhiễm nhiễu nguồn số từ khối Wi-Fi và xung làm tươi màn hình. Ngõ vào sử dụng mô đun micro MEMS kỹ thuật số INMP441 tích hợp sẵn bộ điều biến Sigma-Delta bên trong xuất thẳng tín hiệu số 24 bit theo chuẩn I2S đạt tỷ số tín hiệu trên nhiễu 61 dBA, độ nhạy -26 dBFS và đáp tuyến phẳng từ 60 Hz đến 15 kHz. Chiều phát sử dụng mô đun khuếch đại số lớp D MAX98357A nhận trực tiếp luồng PCM qua một kênh I2S độc lập kéo loa 4 Ohm công suất 3 W mà không cần đường xung nhịp chủ ngoài. Việc tách riêng hoàn toàn hai cổng I2S ở tần số 16 kHz cho chiều thu và 24 kHz cho chiều phát giúp thiết bị linh hoạt tạm tắt thu hoặc xả âm phản hồi mà không phải tái cấu hình bộ định thời âm thanh giữa phiên hội thoại.

![Hình 2.6: Mô đun micro MEMS kỹ thuật số INMP441 và mạch khuếch đại âm thanh MAX98357A](report_assets/reference_images/Hinh_2.6_INMP441_va_MAX98357A.png)

*Hình 2.6. Mô đun micro MEMS kỹ thuật số INMP441 và mạch khuếch đại âm thanh MAX98357A.*

Khối tương tác hiển thị tại chỗ sử dụng mô đun màn hình màu TFT 2,8 inch độ phân giải 320 nhân 240 điểm ảnh dùng bộ điều khiển ST7789V đi kèm tấm cảm ứng điện trở XPT2046. Về thiết kế bus truyền thông, màn hình hiển thị đòi hỏi tốc độ xung cao 20 MHz kết hợp truyền thẳng DMA để đẩy hàng trăm kilobyte khung ảnh màu mỗi giây mà không làm tốn chu kỳ CPU, trong khi bộ điều khiển chạm lại làm việc ở tần số tối đa thấp khoảng 1 MHz kèm ngắt đánh thức. Nếu ghép chung hai linh kiện lên một bus SPI dùng chung, việc khóa chờ chuyển đổi tốc độ xung nhịp dễ gây giật khung hình hoặc làm nhiễu tọa độ chạm. Vì vậy, hệ thống tách màn hình và cảm ứng lên hai bus SPI độc lập, đi kèm điều biến PWM 5 kHz cho đèn nền và một nút nhấn vật lý kích hoạt nhanh trợ lý đám mây.

![Hình 2.7: Mô đun màn hình màu TFT 2,8 inch tích hợp cảm ứng XPT2046](report_assets/reference_images/Hinh_2.7_TFT_2_8_SPI_Clean.jpg)

*Hình 2.7. Mô đun màn hình màu TFT 2,8 inch tích hợp cảm ứng XPT2046.*

### 2.2.2. Các nút mạng Thread Mesh

Các nút cần đủ tài nguyên cho Thread và một chức năng ứng dụng cụ thể, trong khi thiết bị trung tâm còn phải xử lý âm thanh và đồ họa. Nút công tắc dùng ESP32-H2 cùng mô đun rơ-le. Việc đóng ngắt bằng rơ-le phù hợp với yêu cầu chuyển trạng thái hai mức, đồng thời cần xét nguồn cấp và đặc tính của tải thử. Chương trình dùng ngõ điều khiển mức thấp, vì vậy mức không kích phải được thiết lập phù hợp khi khởi tạo. Trạng thái trong khoảng cấp nguồn còn phụ thuộc mạch kéo mức và thiết kế mô đun, cần kiểm tra trên bo thực tế.

Mô đun rơ-le có phần tử cách ly quang, trong đó mức bảo vệ thực tế phụ thuộc cách cấp nguồn và đấu nối trên mạch; do đó quá trình thử nghiệm cần kiểm tra riêng điều kiện cấp nguồn và tải đóng ngắt thực tế.

![Hình 2.8: Mô đun Relay 1 kênh](report_assets/reference_images/Hinh_2.8_Relay_1CH_Module.jpg)

*Hình 2.8. Mô đun Relay 1 kênh.*

Hai nút còn lại gồm nút đèn điều sáng và nút cảm biến môi trường đều sử dụng vi điều khiển ESP32-C6 [6], tận dụng nhân xử lý RISC-V 160 MHz kết hợp bộ thu phát 802.15.4 và ngoại vi điều xung phần cứng. Trên nút đèn điều sáng, bộ tạo xung PWM được thiết kế ở tần số $f_{\text{PWM}} = 5\text{ kHz}$ vượt xa ngưỡng nhạy cảm nhấp nháy của mắt người với độ phân giải 13 bit, tương ứng $2^{13} = 8192$ mức ($d \in [0, 8191]$), cho phép điều chỉnh mịn độ sáng đèn LED ngay cả ở vùng phần trăm thấp, đồng thời lưu bền vững mức sáng cuối vào NVS để tự động khôi phục đúng cường độ ánh sáng sau khi bật lại. Bên cạnh nút nhấn vật lý ghép nối trực tiếp, mạch còn thiết kế cơ chế ghép nối bằng chu kỳ đóng ngắt nguồn để người dùng thao tác ngay từ công tắc tường khi đèn lắp ở vị trí trên cao.

![Hình 2.9: Bo mạch vi điều khiển không dây ESP32-C6](report_assets/reference_images/Hinh_2.9_ESP32_C6_DevKit.jpg)

*Hình 2.9. Bo mạch vi điều khiển không dây ESP32-C6.*

Nút cảm biến môi trường ghép nối ESP32-C6 với mô đun cảm biến nhiệt độ, độ ẩm số DHT11 [25] qua giao thức truyền nối tiếp một dây. Do đặc tính nhiệt ẩm trong phòng dân dụng biến thiên chậm, thiết kế lựa chọn chu kỳ lấy mẫu 60 giây một lần để giữ mức ổn định đo đạc của phần tử cảm biến điện trở và nhiệt điện trở bên trong, đồng thời áp đặt ngưỡng quá hạn dữ liệu 130 giây tại thiết bị trung tâm nhằm gắn cảnh báo nếu nút cảm biến mất kết nối quá hai chu kỳ đo. Bảng 2.1 tổng hợp chuẩn giao tiếp và tài nguyên phần cứng cấp khối của toàn hệ thống trước khi đi vào thiết kế mạng Thread Mesh ở mục 2.2.3.

![Hình 2.10: Mô đun cảm biến nhiệt độ và độ ẩm số DHT11](report_assets/reference_images/Hinh_2.10_DHT11_Sensor_Module.jpg)

*Hình 2.10. Mô đun cảm biến nhiệt độ và độ ẩm số DHT11.*

Bảng 2.1. Tổng hợp chuẩn giao tiếp và tài nguyên phần cứng cấp khối của toàn hệ thống.

| Khối chức năng | Phần cứng lựa chọn | Chuẩn giao tiếp | Tài nguyên và thông số chính |
| :--- | :--- | :--- | :--- |
| Xử lý trung tâm | ESP32-S3 N16R8 [6] | Wi-Fi, I2S, SPI, UART | Hai nhân 240 MHz, Flash 16 MB, Octal PSRAM 8 MB |
| Vô tuyến tại trung tâm | ESP32-H2 [6] | UART Spinel, IEEE 802.15.4 | Bộ thu phát RCP tốc độ UART 460 800 bps |
| Thu tiếng nói | INMP441 [16] | I2S (kênh thu) | Micro MEMS số 24 bit, tần số lấy mẫu 16 kHz |
| Phát lời đáp | MAX98357A và loa [17] | I2S (kênh phát) | Khuếch đại lớp D 3 W, tần số phát 24 kHz |
| Hiển thị và cảm ứng | ST7789V, XPT2046 [23], [24] | Hai bus SPI độc lập, PWM | TFT 2,8 inch độ phân giải 320 × 240, đèn nền PWM 5 kHz |
| Nút công tắc | ESP32-H2, mô đun rơ-le | Thread, ngõ ra số | Đóng ngắt tải thử mức thấp, nút nhấn tại chỗ |
| Nút đèn điều sáng | ESP32-C6, tải LED | Thread, PWM | PWM tần số 5 kHz, độ phân giải 13 bit (8192 mức) |
| Nút đo môi trường | ESP32-C6, DHT11 [25] | Thread, nối tiếp một dây | Chu kỳ lấy mẫu 60 s, quá hạn dữ liệu 130 s |

### 2.2.3. Thiết kế mạng Thread Mesh

![Hình 2.11: Lưu đồ quy trình ghép nối, đăng ký dịch vụ và quản lý nút Thread Mesh](report_assets/diagrams_png/Hinh_2.11_Luu_do_ghep_noi_va_quan_ly_Thread.png)

*Hình 2.11. Lưu đồ quy trình ghép nối, đăng ký dịch vụ và quản lý nút Thread Mesh.*

Một mạng lưới không dây trong đồ án tốt nghiệp không chỉ dừng ở việc truyền nhận gói tin cơ bản trong điều kiện lý tưởng, mà phải giải quyết đầy đủ các bài toán thực tế gồm tách xung đột vô tuyến tại bộ định tuyến biên, ưu tiên phân vùng của thiết bị trung tâm, duy trì ánh xạ địa chỉ IPv6 ổn định bất chấp biến động đường truyền, chống nhận nhầm trong quá trình ghép nối, phân loại độ tin cậy gói tin và phát hiện đúng thời điểm nút mất nguồn. Quá trình quản lý nút gồm gia nhập mạng, đăng ký dịch vụ, tra cứu địa chỉ và theo dõi kết nối. Các cơ chế này phối hợp để nút được nhận diện và truy cập đúng trong cả trường hợp khởi động lại hoặc gián đoạn liên lạc.

#### a) Kiến trúc tách Host–RCP

Tại thiết bị điều khiển trung tâm, ngăn xếp định tuyến biên OpenThread chạy trên bộ xử lý chủ ESP32-S3, còn lớp vật lý và lớp điều khiển truy cập môi trường chuẩn IEEE 802.15.4 nằm trên vi điều khiển vô tuyến ESP32-H2. Để hai vi điều khiển phối hợp như một bộ định tuyến biên hoàn chỉnh, dữ liệu khung vô tuyến và lệnh điều khiển được đóng gói theo giao thức Spinel (giao thức chuẩn của OpenThread chuyên dùng kết nối bộ xử lý chủ Host với mạch thu phát RCP) và truyền nhận qua cổng nối tiếp UART tốc độ 460800 bps. Trên ESP32-H2, toàn bộ dịch vụ tầng ứng dụng và nhật ký gỡ lỗi được tắt nhằm giảm trễ đóng gói và chuyển tiếp khung vô tuyến. Trong thực tế vận hành, nếu đường truyền nối tiếp bị lỏng dây hoặc chip vô tuyến chưa sẵn sàng lúc khởi động, cơ chế mặc định của OpenThread sẽ dừng hệ thống và đẩy thiết bị trung tâm vào vòng lặp khởi động lại liên tục. Để khắc phục điểm yếu này, thiết kế bổ sung cơ chế bắt lỗi mất phản hồi RCP để ghi nhận trạng thái vô tuyến ngoại tuyến, đóng an toàn luồng khởi tạo mạng Thread và chuyển thiết bị trung tâm sang chế độ hoạt động độc lập, giữ cho màn hình cảm ứng, nhận dạng giọng nói tại biên, AI đám mây và ThingsBoard vẫn tiếp tục vận hành bình thường.

#### b) Phân vai trò thiết bị

Ba nút được cấu hình là FTD và có thể đảm nhiệm vai trò định tuyến khi được mạng phân công. Lựa chọn này phù hợp với mô hình sử dụng nguồn cấp thường xuyên và cần truyền bản tin qua nhiều chặng. Đổi lại, nút phải duy trì thu phát và thông tin mạng, nên cấu hình này cần được đánh giá lại nếu chuyển sang thiết bị dùng pin.

Trọng số Leader của thiết bị trung tâm được đặt bằng 255, còn các nút bằng 0. Cấu hình tạo ưu tiên cho phân vùng do trung tâm dẫn đầu khi các phân vùng hợp nhất. Khi liên kết vô tuyến bị đứt, các phân vùng vẫn có thể có Leader riêng. Máy chủ SRP và bộ quản lý thiết bị chạy tại trung tâm, vì vậy khả năng truy cập các dịch vụ này còn phụ thuộc đường truyền từ nút đến trung tâm.

#### c) Định địa chỉ IPv6 ổn định

Trong mạng Thread, mỗi nút sở hữu đồng thời địa chỉ định tuyến ngắn RLOC16 và địa chỉ định danh cố định ML-EID thuộc tiền tố nội lưới fd00:0dad::/64 [19]. Do địa chỉ RLOC16 thay đổi mỗi khi nút đổi nút cha trong cây định tuyến đa chặng, hệ thống sử dụng địa chỉ ML-EID kết hợp máy chủ SRP ánh xạ tên dịch vụ logic của từng nút sang đúng địa chỉ IPv6 hiện thời. Nhằm giảm độ trễ tra cứu và phòng ngừa trường hợp trung tâm vừa khởi động lại, bộ quản lý danh mục thiết bị phân giải địa chỉ theo ba tầng ưu tiên:
1. Lấy ngay địa chỉ nguồn IPv6 vừa thu được từ lưu lượng báo cáo thực tế còn mới trong vòng $T_{\text{fresh}} < 45\text{ s}$.
2. Nếu quá hạn, tra cứu trực tiếp trong bảng SRP hiện thời và đồng bộ vào bộ nhớ NVS.
3. Dự phòng bằng địa chỉ IPv6 lưu bền vững trong NVS cho tới khi nút hoàn tất đăng ký mới.

#### d) Ghép nối DTLS và phân loại bản tin

Quy trình ghép nối sử dụng giao thức mật mã DTLS dựa trên trao đổi khóa xác thực mật khẩu EC-JPAKE trong cửa sổ cấp phép 60 giây trên bộ ủy quyền trung tâm [19]. Khi nhiều nút cũ vẫn phát bản tin định kỳ mỗi 30 giây trong lúc cửa sổ ghép nối mở, hệ thống lọc loại trừ bản tin từ loại thiết bị đã tồn tại trong danh mục và đối chiếu độ tươi của bản ghi SRP sau khi phiên DTLS hoàn tất. Đối với nút đèn điều sáng lắp ở vị trí khó bấm phím vật lý, bộ đếm chu kỳ đóng ngắt nguồn lưu trong NVS yêu cầu thời gian duy trì nguồn $t_{\text{on}}$ trong mỗi lần bật thỏa mãn:

$$1{,}5\text{ s} \le t_{\text{on}} < 5{,}0\text{ s}$$

và lặp lại đủ 3 lần liên tiếp để đưa nút vào chế độ ghép nối (nếu $t_{\text{on}} \ge 5{,}0\text{ s}$, bộ đếm tự xóa về không). Trong truyền thông ứng dụng, các lệnh điều khiển và bản tin công bố gia nhập dùng gói CoAP có xác nhận (CON), còn các bản tin giám sát định kỳ mỗi 30 giây dùng gói CoAP không cần xác nhận (NON) [22].

#### e) Theo dõi kết nối và xử lý nút đã xóa

Do máy chủ SRP vẫn giữ bản ghi thiết bị trong suốt thời gian thuê dù nút đã mất nguồn, hệ thống tách riêng cơ chế giám sát hiện diện dựa trên dấu thời gian bản tin báo cáo thực tế thu nhận tại cổng CoAP trung tâm, ấn định ngưỡng xác nhận ngoại tuyến theo chu kỳ báo cáo $T_{\text{hb}} = 30\text{ s}$:

$$T_{\text{offline}} = 2{,}5 \times T_{\text{hb}} = 75\text{ s}$$

Khi nút đã bị người dùng xóa khỏi danh mục nhưng được cấp nguồn trở lại và gửi bản tin công bố cấu hình cũ, bộ điều phối lập tức đối chiếu danh mục và gửi lệnh buộc rời mạng để nút xóa bỏ cấu hình Thread cục bộ. Toàn bộ tham số quản trị mạng Thread Mesh được tổng hợp tại Bảng 2.2.

Bảng 2.2. Tổng hợp tham số quản trị và truyền thông mạng Thread Mesh.

| Tham số quản trị | Giá trị thiết kế | Vai trò kỹ thuật |
| :--- | :--- | :--- |
| Độ tươi địa chỉ IPv6 đệm | $< 45\text{ s}$ | Ưu tiên địa chỉ từ lưu lượng báo cáo gần nhất |
| Cửa sổ ghép nối DTLS | $60\text{ s}$ | Thời gian mở phiên EC-JPAKE trên bộ ủy quyền |
| Chu kỳ đóng ngắt nguồn đèn | $1{,}5\text{ s} \le t_{\text{on}} < 5{,}0\text{ s}$ ($\times 3$) | Kích hoạt ghép nối không cần bấm nút vật lý |
| Chu kỳ báo cáo định kỳ | $T_{\text{hb}} = 30\text{ s}$ | Duy trì trạng thái sống bằng CoAP NON |
| Ngưỡng xác nhận ngoại tuyến | $T_{\text{offline}} = 75\text{ s}$ | Phát hiện nút mất nguồn độc lập với thuê bao SRP |
| Phân loại bản tin CoAP | CON (lệnh) / NON (định kỳ) | Cân bằng độ tin cậy điều khiển và lưu lượng mạng |

---

## 2.3. Phần mềm và phân tích kỹ thuật thiết kế

### 2.3.1. Kiến trúc phần mềm phân lớp và cơ chế đồng bộ

![Hình 2.12: Sơ đồ kiến trúc phần mềm phân lớp của toàn hệ thống](report_assets/diagrams_png/Hinh_2.12_Kien_truc_phan_mem_he_thong.png)

*Hình 2.12. Sơ đồ kiến trúc phần mềm phân lớp của toàn hệ thống.*

Để hệ thống đa vi điều khiển giữ được tính mô đun rõ ràng, dễ bảo trì khi thay đổi phần cứng hoặc bổ sung tính năng AI và giao diện, phần mềm toàn hệ thống được thiết kế theo mô hình phân lớp tách biệt rõ giữa tầng trình điều khiển phần cứng, tầng giao thức mạng, tầng điều phối xử lý AI và tầng ứng dụng theo trách nhiệm xử lý của từng thành phần.

Lớp trình điều khiển cung cấp chức năng thu âm, phát âm thanh, hiển thị và đọc thao tác chạm. Lớp truyền thông duy trì mạng Thread và kết nối Wi-Fi, chuyển yêu cầu ứng dụng thành bản tin và tiếp nhận phản hồi. Lớp xử lý tổ chức nhận dạng tiếng nói, phiên hội thoại và thông tin trạng thái của các nút. Lớp giao diện sử dụng thông tin này để hiển thị và tiếp nhận thao tác người dùng. Đây là cách phân nhóm theo trách nhiệm. Khi xử lý sự kiện, các thành phần còn trao đổi qua hàng đợi và thông báo để tránh chờ nhau trong tác vụ thu nhận dữ liệu.

Mạch vô tuyến xử lý khung Spinel và thu phát IEEE 802.15.4. Các nút Thread bổ sung lớp ứng dụng cho công tắc, điều sáng hoặc đọc cảm biến trên cùng ngăn xếp mạng. Việc tách trách nhiệm cho phép thay đổi giao diện mà vẫn dùng lại đường điều khiển nút. Một yêu cầu hợp lệ phải được xác định nút đích trước khi gửi, còn phản hồi phải gắn với trạng thái của nút đó để tránh cập nhật nhầm thiết bị.

Phần quản lý trạng thái dùng chung giúp các kênh điều khiển cùng truy cập thông tin công tắc, đèn và cảm biến. Truy cập bộ nhớ được bảo vệ bằng Mutex, còn chênh lệch thời gian giữa yêu cầu và phản hồi được xử lý theo mục 2.5.4. Việc quét kết nối lại Wi-Fi được phối hợp với trạng thái của lượt thoại để giảm ảnh hưởng đến quá trình thu tiếng nói. Các cơ chế này cần được đánh giá khi người dùng thao tác liên tiếp và khi đường mạng bị gián đoạn.

### 2.3.2. Lập lịch đa nhân thời gian thực và kiến trúc bộ nhớ

![Hình 2.13: Sơ đồ phân bổ tác vụ đa nhân và phân tầng bộ nhớ](report_assets/diagrams_png/Hinh_2.13_Quan_ly_tac_vu_da_nhan_va_bo_nho.png)

*Hình 2.13. Sơ đồ phân bổ tác vụ đa nhân và phân tầng bộ nhớ.*

Khi triển khai thực tế trên vi điều khiển hai nhân ESP32-S3 với dung lượng bộ nhớ nội giới hạn nhưng phải xử lý đồng thời đồ họa màu, mã hóa kết nối TLS, ngăn xếp mạng Wi-Fi/Thread và tín hiệu âm thanh liên tục, thiết kế lập lịch tác vụ và phân bổ bộ nhớ quyết định trực tiếp độ ổn định của toàn thiết bị. Phân công tác vụ cần đáp ứng tốc độ âm thanh đầu vào, đồng thời giữ đủ thời gian phục vụ giao diện và truyền tin.

#### a) Phân công tác vụ trên hai nhân

Tác vụ âm thanh phải được phục vụ theo tốc độ phát sinh mẫu, trong khi khối mạng và giao diện có tải thay đổi theo bản tin và thao tác người dùng. Phần mềm bố trí các tác vụ giao diện, điều khiển và giám sát mạng Thread trên Core 0, còn Core 1 đảm nhận thu phát âm thanh, suy luận AI tại biên và truyền nhận thoại đám mây [26]. Đồng thời, thiết kế tách bước lắp khung gói tin WebSocket khỏi bước giải mã JSON và điều khiển CoAP thông qua hàng đợi bản tin trung gian để thời gian chờ nút Thread không làm treo luồng đọc gói tin từ máy chủ. Bảng 2.3 tổng hợp phân bổ tác vụ thời gian thực trên hai nhân xử lý.

Bảng 2.3. Phân bổ tác vụ thời gian thực và mức ưu tiên trên hai nhân ESP32-S3.

| Nhóm tác vụ | Nhân xử lý | Mức ưu tiên | Nhiệm vụ chính |
| :--- | :--- | :--- | :--- |
| Phát âm thanh ra loa | Core 1 | 8 | Đọc bộ đệm vòng phát qua DMA ra kênh I2S 24 kHz |
| Giải mã âm thanh và JSON đám mây | Core 1 | 7 | Phân tích dữ liệu nhận từ WebSocket và gọi hàm điều khiển |
| Thu âm, lọc số, VAD và đánh thức | Core 1 | 6 | Lấy mẫu 16 kHz, lọc thông cao, tách tiếng nói, chạy Mô hình 1 |
| Truyền thoại đám mây | Core 1 | 5 | Đóng gói PCM Base64 và tuần tự hóa ghi WebSocket qua TLS |
| Nút nhấn vật lý | Core 1 | 5 | Theo dõi nút nhấn kích hoạt hoặc hủy lượt thoại |
| Suy luận khẩu lệnh tại biên | Core 1 | 4 | Chạy bất đồng bộ Mô hình 2 trên vùng đệm 1,2 s |
| Điều khiển nút Thread | Core 0 | 5 | Gửi lệnh CoAP tới nút công tắc, đèn và theo dõi xác nhận |
| Giao diện đồ họa cảm ứng | Core 0 | 4 | Vẽ màn hình LVGL và xử lý sự kiện chạm từ XPT2046 |
| Giám sát cảm biến Thread | Core 0 | 4 | Theo dõi chu kỳ cập nhật và cảnh báo quá hạn cảm biến |
| Theo dõi đồng bộ lưới | Core 0 | 3 | Kiểm tra quá hạn phản hồi điều khiển nút chấp hành |
| Bộ định tuyến biên OpenThread | Tự động | 5 | Duy trì ngăn xếp Thread và giao tiếp Spinel với RCP |

#### b) Bộ nhớ hai tầng và khởi tạo an toàn

SRAM nội được dành cho các bộ đệm phục vụ DMA và những vùng cần truy cập trực tiếp từ trình điều khiển ngoại vi, còn các vùng đệm âm thanh và thông điệp kích thước lớn được cấp phát trên Octal PSRAM (với quy ước 1 KB bằng 1 024 byte và 1 MB bằng 1 024 KB). Quy hoạch bộ nhớ hai tầng được tổng hợp trong Bảng 2.4.

Bảng 2.4. Quy hoạch phân tầng bộ nhớ SRAM nội và PSRAM trên thiết bị trung tâm.

| Vùng bộ đệm | Vị trí cấp phát | Dung lượng | Chức năng chính |
| :--- | :--- | :--- | :--- |
| Đệm DMA thu và phát I2S | SRAM nội | 16 × 500 và 10 × 480 khung | Trung chuyển mẫu giữa ngoại vi I2S và tác vụ âm thanh |
| Đệm truyền thẳng màn hình | SRAM nội | Đệm kép 20 dòng | Phục vụ đẩy khung hình LVGL qua DMA lên SPI |
| Bộ đệm vòng phát loa | PSRAM | 1 MB | Hấp thụ biến thiên trễ gói âm thanh từ máy chủ |
| Vùng ghép thông điệp nhận | PSRAM | 768 KB | Chứa hàng đợi thông điệp JSON từ WebSocket |
| Vùng đệm gửi âm thanh | PSRAM | 256 KB | Lưu tạm luồng PCM 16 kHz chờ gửi lên đám mây |
| Vùng giải mã PCM phản hồi | PSRAM | 192 KB | Giải mã Base64 sang PCM 24 kHz trước khi đưa vào vòng phát |

Dung lượng thời gian chứa của bộ đệm phần cứng I2S DMA được xác định từ số bộ mô tả $N_{\text{desc}}$, số khung trên mỗi bộ mô tả $L_{\text{frame}}$ và tần số lấy mẫu $f_s$:

$$T_{\text{DMA}} = \frac{N_{\text{desc}} \times L_{\text{frame}}}{f_s}$$

Thay số theo cấu hình thu ($16$ bộ mô tả $\times$ $500$ khung ở $16\,000\text{ Hz}$) và phát ($10$ bộ mô tả $\times$ $480$ khung ở $24\,000\text{ Hz}$), thời gian đệm phần cứng đạt $T_{\text{RX}} = \frac{16 \times 500}{16000} = 0{,}5\text{ s}$ ($500\text{ ms}$) cho chiều thu và $T_{\text{TX}} = \frac{10 \times 480}{24000} = 0{,}2\text{ s}$ ($200\text{ ms}$) cho chiều phát. Khi tác vụ bị trì hoãn lâu hơn khoảng thời gian này, nguy cơ mất mẫu hoặc ngắt tiếng vẫn tồn tại; do đó, dung lượng DMA luôn phải đi kèm phân cấp ưu tiên tác vụ hợp lý.

Trình tự khởi động mở màn hình và kiểm tra kết nối Thread trước khi khởi tạo âm thanh, sau đó mới thiết lập Wi-Fi và các dịch vụ đám mây. Bộ đệm I2S được cấp trước giai đoạn mở kết nối Wi-Fi để giảm khả năng thiếu khối nhớ liên tục khi các dịch vụ mạng bắt đầu sử dụng SRAM.

Đối với thao tác lưu địa chỉ thiết bị vào NVS, phần mềm xét vị trí ngăn xếp của tác vụ và có cơ chế chuyển việc ghi sang ngữ cảnh phù hợp nếu ngăn xếp nằm trên PSRAM. Thiết kế này xử lý ràng buộc truy cập bộ nhớ ngoài khi ghi flash. Khi đánh giá dài hạn cần quan sát cả thời điểm lưu cấu hình và thời điểm kết thúc nhiều lượt thoại để xác định vùng nhớ đã được giải phóng sau sử dụng.

### 2.3.3. Lựa chọn công cụ phát triển

Việc phát triển đồng bộ cho ba dòng vi điều khiển thuộc hai kiến trúc tập lệnh khác nhau (Xtensa LX7 trên thiết bị trung tâm và RISC-V 32 bit trên mạch vô tuyến và các nút mạng), kết hợp huấn luyện mô hình học sâu nhúng và xử lý dữ liệu âm thanh đặt ra yêu cầu cao về tính đồng nhất và khả năng tối ưu tài nguyên. Toàn bộ nền tảng, thư viện và công cụ được lựa chọn dựa trên phân tích kỹ thuật theo bốn nhóm dưới đây.

#### a) Nền tảng lập trình nhúng

ESP-IDF được lựa chọn do hỗ trợ các dòng vi điều khiển của hệ thống và cho phép cấu hình trực tiếp ngoại vi, tác vụ và vùng cấp phát bộ nhớ. CMake tổ chức các thành phần để phần âm thanh, mạng và giao diện có thể biên dịch trong cùng dự án. Tiêu chí chính là khả năng kiểm soát tài nguyên và tương thích với OpenThread, thư viện suy luận cùng trình điều khiển màn hình.

FreeRTOS được cấu hình tick 1 000 Hz, tạo đơn vị thời gian một mili giây cho các thao tác chờ tính theo tick. Thời điểm tác vụ thực sự chạy còn phụ thuộc ưu tiên, ngắt và tải trên nhân xử lý. Vì vậy, độ chính xác lập lịch cần được phân tích cùng thời gian đọc bộ đệm và thời gian thực hiện tác vụ, thay vì suy ra trực tiếp từ tần số tick.

![Hình 2.14: Giao diện lập trình tích hợp Visual Studio Code kết hợp tiện ích mở rộng ESP-IDF](report_assets/reference_images/Hinh_2.14_VSCode_ESP_IDF.png)

*Hình 2.14. Giao diện lập trình tích hợp Visual Studio Code kết hợp tiện ích mở rộng ESP-IDF.*

#### b) Ngăn xếp truyền thông và bảo mật đa tầng

Thay vì tự xây dựng các trình phân tích gói tin thủ công dễ phát sinh lỗi an toàn bộ nhớ, đồ án khai thác trực tiếp các thành phần chuẩn đã kiểm chứng của ESP-IDF gồm ngăn xếp OpenThread (hỗ trợ đầy đủ bộ định tuyến biên, ủy quyền ghép nối, máy chủ và máy khách SRP, CoAP cùng giao thức Spinel trên UART), ngăn xếp mạng kép lwIP, thư viện mật mã mbedTLS cho kênh TLS/WSS và DTLS, phân giải tên cục bộ mDNS cùng bộ thành phần WebSocket hai chiều, MQTT và máy chủ web HTTP cho cấu hình Wi-Fi ban đầu. Các thành phần này hỗ trợ trực tiếp cấu hình ép cấp phát bộ đệm mạng lên PSRAM để tiết kiệm tối đa RAM nội.

#### c) Nền tảng huấn luyện AI biên Edge Impulse

Đối với bài toán học máy chạy trên vi điều khiển, Edge Impulse Studio được chọn làm công cụ thiết kế và huấn luyện mô hình tại biên với các khối cấu hình đầu vào, trích xuất đặc trưng và phân loại. Nền tảng cung cấp quy trình khép kín từ kiểm tra phân bố mẫu theo từng nhãn dữ liệu, thiết lập khối trích xuất đặc trưng MFCC với cửa sổ trượt và bước nhảy xác định, xây dựng và huấn luyện mạng nơ-ron tích chập, đánh giá bằng ma trận nhầm lẫn trên tập kiểm định tới bước lượng tử hóa toàn phần trọng số sang số nguyên 8 bit INT8. Điểm quyết định khi triển khai xuống phần cứng nhúng nằm ở trình biên dịch EON Compiler của Edge Impulse: thay vì nhúng trình thông dịch TensorFlow Lite Micro tốn bộ nhớ cho biểu đồ mạng lúc chạy, EON Compiler biên dịch thẳng kiến trúc mô hình thành mã nguồn C++ tĩnh tối ưu kết hợp bộ nhân tăng tốc ESP-NN tận dụng tập lệnh vectơ SIMD trên ESP32-S3, cắt giảm đáng kể RAM đỉnh và thời gian suy luận thực tế.

![Hình 2.15: Quy trình thiết kế khối trích xuất đặc trưng và huấn luyện mạng phân loại trên Edge Impulse Studio](report_assets/reference_images/Hinh_2.15_ref_EI_Create_Impulse.png)

*Hình 2.15. Quy trình thiết kế khối trích xuất đặc trưng và huấn luyện mạng phân loại trên Edge Impulse Studio (Nguồn: Edge Impulse)*

#### d) Công cụ thu thập dữ liệu, xử lý âm thanh và giao diện

![Hình 2.16: Sơ đồ quy trình công cụ thu thập, chuyển đổi và tiền xử lý dữ liệu âm thanh](report_assets/diagrams_png/Hinh_2.16_Cong_cu_thu_thap_va_xu_ly_am_thanh.png)

*Hình 2.16. Sơ đồ quy trình công cụ thu thập, chuyển đổi và tiền xử lý dữ liệu âm thanh.*

Bản thu trên điện thoại hoặc máy tính có thể khác bản thu của INMP441 về đáp tuyến, mức biên độ và điều kiện nhiễu. Vì vậy, đồ án lựa chọn thu trực tiếp một phần dữ liệu bằng micro của thiết bị thay vì chỉ sử dụng bản thu ngoài. Chế độ thu mẫu riêng cung cấp bản WAV qua Wi-Fi để công cụ Python tải về và gán nhãn. Các bản thu ngoài được chuyển đổi bằng Python, FFmpeg và pydub về WAV đơn kênh, 16 bit, 16 kHz trước khi đưa vào dự án học máy. Cách tổ chức này thống nhất định dạng và giữ được dữ liệu từ phần cứng đích; mức cải thiện độ chính xác phải được đánh giá bằng phép thử đối chứng nếu cần kết luận riêng về tác dụng của nguồn thu.

Ở giai đoạn vận hành, thư viện ESP-SR [7] và WebRTC VAD phục vụ xử lý tín hiệu cùng xác định khoảng có tiếng nói. LVGL [18] đảm nhiệm giao diện, thư viện cảm biến cung cấp dữ liệu DHT11 [25], còn cJSON phân tích thông điệp dịch vụ. Các công cụ được lựa chọn theo khả năng tích hợp với ESP-IDF và yêu cầu bộ nhớ. Quy trình thu và chuyển đổi dữ liệu được trình bày tại mục này; các nguyên tắc chuẩn hóa đầu vào suy luận được phân tích riêng ở mục 2.4.3.

---

## 2.4. Đề xuất mô hình học máy nhận dạng từ khóa

### 2.4.1. Mô hình từ khóa đánh thức và mô hình khẩu lệnh

![Hình 2.17: Hai mô hình nhận dạng tại biên và phiên thoại đám mây](report_assets/diagrams_png/Hinh_2.17_Kien_truc_hai_mo_hinh_AI_bien.png)

*Hình 2.17. Hai mô hình nhận dạng tại biên và phiên thoại đám mây.*

Bộ nhận dạng phải theo dõi âm thanh trong thời gian dài nhưng chỉ thực hiện lệnh khi người dùng bắt đầu tương tác. Kiến trúc hai mô hình cho phép đặt tiêu chí riêng cho bước đánh thức và bước phân loại khẩu lệnh. Chi phí là cần hai bộ trọng số, hai quy trình chuẩn bị đầu vào và một khoảng chuyển từ đánh thức sang nghe lệnh.

Mô hình đánh thức luôn quét trượt liên tục trên luồng âm thanh 16 kHz ở cửa sổ độ dài 1,0 giây với bước nhảy 250 ms (tương ứng 4 lần suy luận mỗi giây) để tìm cụm từ đánh thức "Hey Cherry". Điểm thiết kế quan trọng của Mô hình 1 là bổ sung riêng một lớp chặn nhầm gồm các từ và cụm âm phát âm gần giống với từ khóa mục tiêu bên cạnh lớp nhiễu nền và tiếng nói khác. Chỉ khi Mô hình 1 xác nhận vượt ngưỡng tin cậy, hệ thống mới kích hoạt Mô hình 2 đánh giá theo lượt trên cửa sổ 1,2 giây để phân loại bốn khẩu lệnh điều khiển cục bộ (bật đèn, tắt đèn, bật công tắc, tắt công tắc) hoặc nhận diện thuộc hai lớp loại trừ (nhiễu nền, câu khác) nhằm định tuyến sang AI Cloud khi có mạng Internet.

Hai nhiệm vụ có tiêu chí lỗi khác nhau. Ở trạng thái chờ, một lần nhận nhầm có thể tự mở lượt tương tác khi người dùng không yêu cầu. Sau đánh thức, một lần nhầm giữa bật và tắt có thể tác động sai trạng thái của thiết bị. Vì vậy, tăng độ nhạy cần được đánh đổi với tỷ lệ kích hoạt và điều khiển nhầm. Thiết kế sử dụng điểm của các lớp nền để từ chối những đầu vào chưa đủ rõ, đồng thời cần kiểm tra các lệnh dễ nhầm bằng ma trận phân loại và số lượt thực hiện trên thiết bị.

### 2.4.2. Trích xuất đặc trưng MFCC và mạng CNN

![Hình 2.18: Sơ đồ khối trích xuất đặc trưng MFCC và mạng CNN lượng tử hóa INT8](report_assets/diagrams_png/Hinh_2.18_Trich_xuat_MFCC_va_mang_CNN_INT8.png)

*Hình 2.18. Sơ đồ khối trích xuất đặc trưng MFCC và mạng CNN lượng tử hóa INT8.*

Từ quy trình huấn luyện trên Edge Impulse Studio đã trình bày ở mục 2.3.3, hai mô hình tại biên chuyển hóa tín hiệu âm thanh thành ma trận đặc trưng MFCC trước khi đi qua mạng nơ-ron tích chập một chiều lượng tử hóa INT8 để phân loại từ khóa và khẩu lệnh.

Khối trích xuất MFCC sử dụng $N_{\text{MFCC}} = 16$ hệ số cepstral trên 32 bộ lọc Mel với kích thước FFT 256 điểm, độ dài khung $L_w = 320$ mẫu ($20\text{ ms}$), bước dịch $L_s = 240$ mẫu ($15\text{ ms}$), hệ số nhấn trước $\alpha = 0{,}98$ và lọc cắt thấp 80 Hz nhằm loại tạp âm nền tần số thấp ngay ở khâu đặc trưng [5]. Số khung và kích thước véc-tơ đặc trưng đầu vào của mỗi mô hình được tính theo công thức:

$$N_{\text{frames}} = \left\lfloor \frac{N - L_w}{L_s} \right\rfloor + 1, \quad D = N_{\text{frames}} \times N_{\text{MFCC}}$$

Với $N = 16\,000$ mẫu ở Mô hình 1 thu được $N_{\text{frames}} = 66$ và $D = 66 \times 16 = 1056$; với $N = 19\,200$ mẫu ở Mô hình 2 thu được $N_{\text{frames}} = 79$ và $D = 79 \times 16 = 1264$. Tiếp nối là ba tầng tích chập một chiều với tầng đầu 16 bộ lọc nhân kích thước 5 và hai tầng kế tiếp 32 rồi 64 bộ lọc nhân kích thước 3 xen kẽ các lớp MaxPooling cùng lớp Dropout 0,25, kết thúc bằng tầng Flatten và Dense với hàm Softmax ở đầu ra, được lượng tử hóa INT8 và biên dịch tĩnh qua EON Compiler giữ vùng nhớ Tensor Arena dưới 5 KB cho mỗi mô hình [5]. Bảng 2.5 tổng hợp đầy đủ các tham số thiết kế của hai mô hình.

Bảng 2.5. Tham số thiết kế khối trích xuất MFCC và kiến trúc mạng CNN của hai mô hình tại biên.

| Tham số thiết kế | Mô hình 1: Từ khóa đánh thức | Mô hình 2: Khẩu lệnh điều khiển |
| :--- | :--- | :--- |
| Dự án trên Edge Impulse | Dự án 1142431 | Dự án 1147290 |
| Độ dài cửa sổ đầu vào | 1,0 giây (16000 mẫu @ 16 kHz) | 1,2 giây (19200 mẫu @ 16 kHz) |
| Chế độ phân tích | Trượt liên tục mỗi 250 ms (4 lần/giây) | Đánh giá theo lượt (dịch tâm ±2000 mẫu) |
| Cấu hình đặc trưng MFCC | 16 hệ số, 32 bộ lọc Mel, FFT 256, khung 20 ms/15 ms, cắt thấp 80 Hz | 16 hệ số, 32 bộ lọc Mel, FFT 256, khung 20 ms/15 ms, cắt thấp 80 Hz |
| Kích thước véc-tơ đặc trưng | 1056 phần tử (66 khung nhân 16 hệ số) | 1264 phần tử (79 khung nhân 16 hệ số) |
| Kiến trúc mạng CNN | Ba tầng Conv1D (16 nhân 5, 32 nhân 3, 64 nhân 3) + MaxPooling + Dropout 0,25 -> Flatten 576 -> Output 4 lớp | Ba tầng Conv1D (16 nhân 5, 32 nhân 3, 64 nhân 3) + MaxPooling + Dropout 0,25 -> Flatten 640 -> Output 6 lớp |
| Các lớp đầu ra | 4 lớp: từ khóa "Hey Cherry", nhiễu nền, từ gần âm, câu khác | 6 lớp: bật công tắc, bật đèn, tắt công tắc, tắt đèn, nhiễu nền, câu khác |
| Vùng nhớ Tensor Arena (INT8) | 4496 byte (xấp xỉ 4,39 KB) | 4880 byte (xấp xỉ 4,77 KB) |

### 2.4.3. Tổ chức tập dữ liệu và chuẩn hóa tín hiệu

Tập dữ liệu cần phản ánh đặc tính micro trên thiết bị, sự khác nhau giữa các giọng nói và tiếng nền trong môi trường sử dụng. Thiết kế sử dụng các nhóm từ khóa, câu lệnh, tiếng ồn và câu ngoài tập lệnh; mô hình đánh thức có thêm nhóm gần âm để kiểm tra trường hợp dễ kích hoạt nhầm. Tỷ lệ huấn luyện và kiểm định được tổ chức ở mức khoảng 80% và 20%, giữ các cửa sổ sinh từ cùng một bản ghi trong cùng tập.

Khi triển khai suy luận trên thiết bị, tín hiệu đầu vào của hai mô hình áp dụng hai cơ chế chuẩn hóa khác nhau:
- Với Mô hình 1 quét trượt liên tục, bộ chuẩn hóa dùng trung vị 3 điểm trên 4 khung quét gần nhất kết hợp ngưỡng năng lượng tối thiểu để tránh méo hệ số khuếch đại do xung va chạm đột ngột. Để ngăn kích hoạt nhầm trước từ gần âm, bộ quyết định khóa suy luận trong 350 ms ngay khi điểm lớp gần âm $p_{\text{sim}}$ và điểm từ khóa $p_{\text{kw}}$ thỏa mãn:
  $$(p_{\text{sim}} \ge 0{,}70) \;\lor\; \bigl(p_{\text{sim}} \ge 0{,}55 \;\land\; p_{\text{sim}} > 1{,}5\,p_{\text{kw}}\bigr)$$
- Với Mô hình 2 đánh giá khẩu lệnh theo lượt sau tiếng chuông báo, biên độ được chuẩn hóa theo phân vị 95 phần trăm năng lượng khung, căn chỉnh lời nói về tâm khung 1,2 giây và đệm khoảng trống hai đầu bằng đoạn nhiễu nền êm nhất đo được trong phòng. Nhãn cao nhất $c^* = \arg\max_i p_i$ chỉ được chấp nhận là lệnh cục bộ hợp lệ khi đồng thời thỏa mãn:
  $$c^* \in \mathcal{C}_{\text{cmd}}, \quad p_{c^*} \ge 0{,}65, \quad p_{c^*} - p_{\text{unknown}} \ge 0{,}20, \quad p_{c^*} - p_{\text{noise}} \ge 0{,}20$$
  trong đó $\mathcal{C}_{\text{cmd}}$ là tập bốn nhãn lệnh điều khiển, còn $p_{\text{unknown}}$ và $p_{\text{noise}}$ lần lượt là điểm tin cậy của lớp câu khác và lớp nhiễu nền.

Toàn bộ các tham số chuẩn hóa và ngưỡng quyết định cụ thể của hai mô hình được tổng hợp trong Bảng 2.6.

Bảng 2.6. Tham số chuẩn hóa tín hiệu và ngưỡng quyết định của hai mô hình tại biên.

| Tham số xử lý và quyết định | Mô hình 1: Từ khóa đánh thức | Mô hình 2: Khẩu lệnh điều khiển |
| :--- | :--- | :--- |
| Phương pháp ước lượng biên độ chuẩn hóa | Trung vị 3 điểm trên 4 khung quét gần nhất | Phân vị 95 phần trăm năng lượng khung |
| Mức biên độ mục tiêu và giới hạn khuếch đại | Đích 24500, khuếch đại tối đa 14 lần | Chuẩn hóa tuyến tính về toàn dải chuẩn |
| Ngưỡng năng lượng đầu vào tối thiểu | Đỉnh thô tối thiểu 160, sau khuếch đại 2000 | Căn chỉnh tâm và dịch chuyển ±2000 mẫu |
| Xử lý khoảng trống biên khung | Giữ liên tục theo cửa sổ trượt 250 ms | Lấp bằng đoạn nhiễu nền êm nhất đo được |
| Cơ chế chống kích hoạt nhầm | Khóa 350 ms theo điều kiện ngưỡng lớp gần âm | Kiểm tra ngưỡng điểm và khoảng cách với nhiễu, câu khác |
| Điều kiện xác nhận đầu ra | Kết hợp điểm từ khóa, điểm các lớp còn lại và hai cửa sổ liên tiếp khi cần | Nhãn cao nhất thuộc tập lệnh và đạt đồng thời ba điều kiện điểm |

---

## 2.5. Phương pháp xử lý giọng nói và điều khiển thiết bị

### 2.5.1. Tiền xử lý âm thanh và phát hiện tiếng nói

![Hình 2.19: Sơ đồ chuỗi xử lý tiền xử lý âm thanh và phát hiện tiếng nói](report_assets/diagrams_png/Hinh_2.19_Duong_ong_tien_xu_ly_am_thanh.png)

*Hình 2.19. Sơ đồ chuỗi xử lý tiền xử lý âm thanh và phát hiện tiếng nói.*

Tín hiệu PCM 16 kHz đọc về từ micro chứa đồng thời thành phần dịch điện áp một chiều, tiếng ù tần số cực thấp từ thiết bị điện và tạp âm phòng biến thiên theo thời gian. Trước khi đi vào khối tách tiếng nói và nhận dạng, tín hiệu qua bộ lọc thông cao IIR Butterworth bậc hai [8] có hàm truyền:

$$H(z) = \frac{b_0 + b_1 z^{-1} + b_2 z^{-2}}{1 + a_1 z^{-1} + a_2 z^{-2}}$$

với tần số cắt $f_c = 120\text{ Hz}$ tại $f_s = 16\,000\text{ Hz}$ ($Q = 0{,}7071$) để triệt thành phần một chiều và tiếng ù thấp. Song song đó, bộ ước lượng nền nhiễu $N_{\text{ema}}[n]$ cập nhật theo trung bình trượt mũ (EMA) dựa trên biên độ hiệu dụng $\text{RMS}[n]$ của các khung không phải tiếng nói (giới hạn trong đoạn $[15, 180]$):

$$N_{\text{ema}}[n] = \begin{cases} 0{,}85\,N_{\text{ema}}[n-1] + 0{,}15\,\text{RMS}[n], & \text{RMS}[n] < N_{\text{ema}}[n-1] \\ 0{,}985\,N_{\text{ema}}[n-1] + 0{,}015\,\text{RMS}[n], & N_{\text{ema}}[n-1] \le \text{RMS}[n] \le 1{,}8\,N_{\text{ema}}[n-1] \\ 0{,}99\,N_{\text{ema}}[n-1] + 0{,}01\,\text{RMS}[n], & \text{RMS}[n] > 1{,}8\,N_{\text{ema}}[n-1] \text{ quá 50 khung} \end{cases}$$

Các tham số tiền xử lý và tách tiếng nói của hệ thống được cấu hình như sau:
- Bộ lọc thông cao: IIR Butterworth bậc hai, tần số cắt 120 Hz.
- Bộ tách tiếng nói: WebRTC VAD Mode 3 hoạt động trên khung 30 ms [7].
- Tiền khuếch đại đầu vào VAD: nhân hệ số cố định $\times 4$ trước khi đánh giá khung tiếng nói.
- Bộ đệm Pre-roll: lưu giữ $480\text{ ms}$ âm thanh ngay trước thời điểm xác nhận bắt đầu câu để ghép vào đầu lượt thu, giảm mất phụ âm đầu.
- Giới hạn lượt thu: áp đặt ngưỡng kết thúc theo khoảng im lặng và nút gửi chủ động trên màn hình khi tiếng nền kéo dài.

### 2.5.2. Thiết kế máy trạng thái xử lý giọng nói

![Hình 2.20: Sơ đồ máy trạng thái hữu hạn xử lý tương tác giọng nói](report_assets/diagrams_png/Hinh_2.20_May_trang_thai_xu_ly_giong_noi.png)

*Hình 2.20. Sơ đồ máy trạng thái hữu hạn xử lý tương tác giọng nói.*

Toàn bộ vòng đời tương tác giọng nói giữa người dùng, suy luận tại biên và dịch vụ đám mây phải phối hợp chặt chẽ giữa chiều thu micro và chiều phát loa để tránh hiện tượng thiết bị tự nghe lại chính âm thanh chuông báo hoặc giọng nói phản hồi do mình phát ra. Khi có Wi-Fi, kết nối đám mây có thể được chuẩn bị sớm trong lúc âm thanh và đoạn Pre-roll vẫn đang giữ ở bộ đệm cục bộ chờ kết quả Mô hình 2, nhờ đó chỉ truyền dữ liệu ra mạng khi câu nói không thuộc tập lệnh tại biên hoặc người dùng chủ động mở hội thoại. Các chuyển đổi trạng thái và tham số thời gian được tổng hợp trong Bảng 2.7.

Bảng 2.7. Bảng chuyển đổi trạng thái máy trạng thái hữu hạn xử lý giọng nói.

| Trạng thái hiện tại | Sự kiện kích hoạt | Hành động và tham số thời gian | Trạng thái kế tiếp |
| :--- | :--- | :--- | :--- |
| Chờ đánh thức | Phát hiện từ khóa "Hey Cherry" | Phát chuông báo 450 ms, tắt thu micro 680 ms chống dội chuông, mở cửa sổ nghe 4,02 s | Nghe khẩu lệnh |
| Chờ đánh thức | Nhấn nút vật lý hoặc chạm màn hình | Chuẩn bị kết nối Gemini Live API nếu có Wi-Fi, ghép đệm Pre-roll 480 ms | Trao đổi thoại |
| Nghe khẩu lệnh | Khớp một trong bốn lệnh Mô hình 2 | Gửi lệnh CoAP tới nút Thread đích, cập nhật giao diện | Chờ đánh thức |
| Nghe khẩu lệnh | Không khớp lệnh biên và có Wi-Fi | Chuyển tiếp âm thanh đã đệm sang phiên thoại đám mây | Trao đổi thoại |
| Nghe khẩu lệnh | Hết thời gian 4,02 s hoặc nhấn hủy | Hủy lượt thu hiện hành, xóa bộ đệm tạm | Chờ đánh thức |
| Trao đổi thoại | Ngắt câu (im lặng hoặc chạm gửi) | Đóng khung kết thúc lượt nói, chờ dữ liệu phản hồi từ máy chủ | Phát lời đáp |
| Phát lời đáp | Nhận hết âm thanh hoặc hết thời gian chờ | Tạm bỏ qua âm thu khi đang phát loa, khôi phục bộ nhận dạng sau khi phát xong | Chờ đánh thức |

### 2.5.3. Giao tiếp Gemini Live API và bộ đệm âm thanh

![Hình 2.21: Sơ đồ luồng giao tiếp Gemini Live API và bộ đệm bù trễ phát âm thanh](report_assets/diagrams_png/Hinh_2.21_Luong_giao_tiep_Gemini_Live_va_bo_dem.png)

*Hình 2.21. Sơ đồ luồng giao tiếp Gemini Live API và bộ đệm bù trễ phát âm thanh.*

Thiết bị trao đổi âm thanh và yêu cầu điều khiển với Gemini Live API qua một kết nối WebSocket có TLS cho phiên thoại, với tác vụ thu nhận và xử lý dữ liệu riêng.

Luồng thoại đặt ra yêu cầu tuần tự hóa dữ liệu gửi, tách việc thu nhận khỏi xử lý thông điệp và duy trì đủ mẫu để phát âm thanh. Các cơ chế tương ứng được phân tích dưới đây.

#### a) Tuần tự ghi TLS và giữ phiên kết nối

Trên đường truyền WebSocket gửi lên máy chủ, cả luồng khung âm thanh Base64 lẫn bản tin phản hồi thực thi hàm điều khiển thiết bị có thể phát sinh đồng thời từ các tác vụ khác nhau. Để khung dữ liệu TLS không bị xé lẻ hoặc đan xen gây đứt phiên, mọi thao tác ghi đều đi qua một điểm ghi duy nhất khóa bằng Mutex, đồng thời mở kết nối từ đầu lượt nói và duy trì giữ phiên cho các lượt hỏi kế tiếp [14].

#### b) Tách lắp khung mạng và xử lý lệnh

Khối nhận ghép các phần của thông điệp vào vùng đệm rồi chuyển sang hàng đợi để khối xử lý đọc và giải mã thành âm thanh hoặc yêu cầu gọi hàm. Phương án này giảm thời gian giữ tác vụ nhận trong bước giải mã và điều khiển thiết bị; trường hợp thông điệp vượt vùng ghép khung được xử lý bằng đóng phiên để phục hồi.

#### c) Bộ đệm phát loa và bù trễ

Âm thanh từ máy chủ đến không đều theo thời gian, trong khi bộ phát cung cấp mẫu liên tục ở tốc độ 24 kHz thông qua bộ đệm vòng trên PSRAM. Trước khi phát, hệ thống tích lũy đủ ngưỡng đệm ban đầu và chuyển sang tích lũy lại khi xảy ra thiếu dữ liệu giữa câu để giảm nguy cơ ngắt tiếng. Toàn bộ tham số phiên thoại Gemini Live API và bộ đệm phát loa được tổng hợp tại Bảng 2.8.

Bảng 2.8. Tổng hợp tham số phiên thoại Gemini Live API và bộ đệm phát loa.

| Thành phần xử lý | Tham số thiết kế | Vai trò kỹ thuật |
| :--- | :--- | :--- |
| Chu kỳ đóng gói gửi âm thanh | $180\text{ ms}$ ($5\,760\text{ byte}$ PCM) | Giảm tần suất ghi Base64 qua WebSocket TLS |
| Thời gian giữ phiên kết nối | $15\text{ s}$ sau phản hồi | Loại bỏ độ trễ bắt tay TLS ở lượt hỏi kế tiếp |
| Bộ đệm vòng phát loa | $1\text{ MB}$ trên PSRAM @ $24\text{ kHz}$ | Hấp thụ biến thiên trễ gói âm thanh từ máy chủ |
| Tích lũy đệm trước khi phát | $900\text{ ms}$ (giới hạn chờ $1\,200\text{ ms}$) | Tạo dự phòng mẫu ban đầu khi bắt đầu phát lời đáp |
| Ngưỡng phát hiện thiếu dữ liệu | $450\text{ ms}$ không có gói mới | Nhận biết gián đoạn đường truyền trong lúc đang phát |
| Tích lũy lại khi hụt đệm | $400\text{ ms}$ (giới hạn chờ $500\text{ ms}$) | Phục hồi mức đệm an toàn trước khi phát tiếp |

### 2.5.4. Cơ chế đồng bộ trạng thái thiết bị

![Hình 2.22: Sơ đồ quản lý yêu cầu và phản hồi trạng thái thiết bị](report_assets/diagrams_png/Hinh_2.22_Dong_bo_trang_thai_bon_kenh.png)

*Hình 2.22. Sơ đồ quản lý yêu cầu và phản hồi trạng thái thiết bị.*

Khi đồng thời tồn tại bốn kênh điều khiển độc lập gồm giọng nói tại biên, gọi hàm Gemini Live API, màn hình cảm ứng kết hợp nút nhấn vật lý và điều khiển từ xa trên ThingsBoard Cloud, bộ quản lý trạng thái sử dụng Mutex bảo vệ dữ liệu dùng chung và theo dõi riêng mức đặt với trạng thái nút đã xác nhận.

Bản tin định kỳ có thể rời nút trước khi lệnh mới đến và được trung tâm nhận sau lúc giao diện đã cập nhật mức đặt. Do đó, phần mềm áp dụng khoảng chờ xác nhận $\Delta t \le 3{,}6\text{ s}$ cho từng nút chấp hành để lọc bỏ trạng thái cũ chưa đồng bộ:
- Đối với nút công tắc: bỏ qua bản tin báo cáo nếu trạng thái báo về trái với mức đặt mục tiêu ($S_{\text{report}} \neq S_{\text{target}}$).
- Đối với nút đèn điều sáng: bỏ qua bản tin báo cáo nếu độ sáng báo về lệch quá 5 điểm phần trăm so với mức đặt mục tiêu ($|B_{\text{report}} - B_{\text{target}}| > 5\%$).
- Kết thúc sớm và khôi phục quá hạn: phản hồi xác nhận khớp mức đặt kết thúc ngay khoảng chờ; nếu giao dịch hết thời gian chờ hoặc báo lỗi, phần mềm khôi phục giá trị đã xác nhận gần nhất (hoặc giá trị lưu trước khi phát lệnh).

---

## 2.6. Giao diện người dùng và quản lý thiết bị

### 2.6.1. Giao diện điều khiển trên màn hình cảm ứng

![Hình 2.23: Sơ đồ chuyển đổi các màn hình giao diện cảm ứng LVGL](report_assets/diagrams_png/Hinh_2.23_Luong_giao_dien_man_hinh_cam_ung.png)

*Hình 2.23. Sơ đồ chuyển đổi các màn hình giao diện cảm ứng LVGL.*

Giao diện đồ họa tại chỗ trên màn hình màu TFT 2,8 inch được thiết kế hướng tới thao tác trực quan bằng tiếng Việt có dấu trên năm màn hình và hộp thoại. Lưu đồ chuyển đổi trạng thái giữa năm màn hình được trình bày ở Hình 2.23, còn khung bố cục các màn hình được trình bày tại Hình 2.24.

![Hình 2.24: Khung bố cục giao diện cảm ứng](report_assets/diagrams_png/Hinh_2.24_Khung_giao_dien_man_hinh_LVGL.png)

*Hình 2.24. Khung bố cục giao diện cảm ứng.*

Khi được cấp nguồn, màn hình khởi động hiển thị biểu tượng hệ thống kèm thanh tiến trình phần trăm phản ánh từng bước nạp phần cứng âm thanh, màn hình và ngăn xếp mạng. Trường hợp chưa có thông tin Wi-Fi gia đình trong NVS, màn hình chuyển sang màn hình cấu hình hiển thị mã QR kết hợp thông tin điểm phát tạm thời SoftAP để người dùng quét kết nối nhanh bằng điện thoại. Khi vận hành bình thường, màn hình chờ hiển thị nổi bật giờ địa phương đồng bộ qua SNTP, ngày tháng, nhiệt độ và độ ẩm phòng kèm biểu tượng tình trạng Wi-Fi và số nút Thread đang kết nối.

Bảng điều khiển nhóm thông tin thành thiết bị, môi trường và cấu hình hệ thống để người dùng tiếp cận thao tác theo mục đích. Đối với công tắc và đèn, giá trị hiển thị cần được cập nhật theo thông tin do phần quản lý trạng thái cung cấp. Khi giao dịch thất bại, giao diện phải phản ánh lại kết quả xử lý để tránh giữ mức đặt chưa được nút xác nhận.

Với cảm biến, tình trạng ngoại tuyến và số đo quá hạn biểu thị hai vấn đề khác nhau. Nút có thể còn gửi bản tin duy trì kết nối nhưng lần đọc cảm biến chưa thành công. Thiết kế hiển thị cần giúp người dùng nhận ra giá trị gần nhất còn hợp lệ hay đã cũ. Cửa sổ thêm thiết bị giới hạn thời gian ghép nối và hiển thị ứng viên để tránh thao tác ngoài ý muốn.

Cửa sổ thoại cung cấp thao tác gửi và hủy. Nút gửi hỗ trợ kết thúc câu khi tiếng nền làm bộ phát hiện tiếng nói khó xác định khoảng im lặng. Nút hủy cho phép thoát khi người dùng thay đổi yêu cầu hoặc kết nối chậm. Việc giảm độ sáng sau thời gian không thao tác giúp hạn chế tiêu thụ của màn hình, đồng thời giao diện cần khôi phục khả năng thao tác khi có tương tác mới.

### 2.6.2. Giám sát và điều khiển trên ThingsBoard Cloud

![Hình 2.25: Sơ đồ trao đổi dữ liệu và điều khiển trên nền tảng ThingsBoard Cloud](report_assets/diagrams_png/Hinh_2.25_Trao_doi_du_lieu_ThingsBoard.png)

*Hình 2.25. Sơ đồ trao đổi dữ liệu và điều khiển trên nền tảng ThingsBoard Cloud.*

Thiết bị trung tâm kết nối với ThingsBoard Cloud qua giao thức MQTT trên nền TCP với chu kỳ giữ kết nối 30 giây và xác thực bằng mã truy cập thiết bị [15]. Dữ liệu trao đổi với nền tảng được chia thành ba nhóm kênh:
- Thuộc tính định danh thiết bị: gửi sau khi kết nối MQTT, gồm địa chỉ vật lý, phiên bản phần mềm và loại thiết bị.
- Dữ liệu đo lường chuỗi thời gian: chứa trạng thái công tắc, mức sáng đèn và số đo cảm biến hợp lệ phục vụ bảng điều khiển và đồ thị lịch sử.
- Yêu cầu gọi thủ tục từ xa RPC: tiếp nhận lệnh điều khiển từ giao diện web chuyển xuống bộ điều phối Thread và phản hồi xác nhận sau khi giao dịch CoAP hoàn tất.

Để giảm tải gửi bản tin trùng lặp lên máy chủ khi trạng thái các tải chấp hành không đổi, phần mềm áp dụng bộ lọc deadband và chỉ bỏ qua bản tin cảm biến ít biến thiên khi thỏa mãn đồng thời:

$$|T_{\text{curr}} - T_{\text{last}}| < 0{,}15\,^\circ\text{C} \;\land\; |H_{\text{curr}} - H_{\text{last}}| < 0{,}8\%$$

trong đó $T_{\text{curr}}, H_{\text{curr}}$ là nhiệt độ, độ ẩm hiện tại và $T_{\text{last}}, H_{\text{last}}$ là giá trị của lần gửi hợp lệ liền trước. Khi kết nối MQTT khôi phục sau gián đoạn, trung tâm chủ động gửi lại trạng thái hiện hành để đồng bộ máy chủ.

---

## 2.7. Kết luận chương 2

Chương 2 đã xác định trách nhiệm của thiết bị trung tâm, mạch vô tuyến và ba loại nút Thread. Phân công tác vụ và bộ đệm nhằm đáp ứng tốc độ thu, phát âm thanh trong khi vẫn cập nhật giao diện. Bộ quản lý trạng thái xét riêng lệnh yêu cầu, phản hồi của nút và dữ liệu quá hạn. Với hai mô hình nhận dạng, độ dài cửa sổ và ngưỡng quyết định được lựa chọn cho hai nhiệm vụ khác nhau. Hiệu quả của các lựa chọn này cần được đánh giá bằng kết quả mô hình và số đo trên sản phẩm ở Chương 3.

---
# CHƯƠNG 3: TRIỂN KHAI VÀ ĐÁNH GIÁ HỆ THỐNG

Chương 3 trình bày kết quả triển khai toàn bộ bản thiết kế ở Chương 2 thành hệ thống hoàn chỉnh ngoài thực tế, bao gồm hoàn thiện và đưa vào vận hành thiết bị điều khiển trung tâm, thiết lập mạng Thread Mesh với ba nút thiết bị, xây dựng giao diện màn hình cảm ứng TFT và bảng giám sát ThingsBoard Cloud, cùng quá trình huấn luyện và kiểm thử hai mô hình nhận dạng giọng nói trên Edge Impulse Studio. Cuối chương là tổng hợp các kết quả vận hành thực tế, đánh giá hiệu năng, hạn chế và hướng phát triển của đồ án.

## 3.1. Triển khai hệ thống thực tế

### 3.1.1. Triển khai thiết bị điều khiển trung tâm

Thiết bị điều khiển trung tâm được lắp từ ESP32-S3, mạch vô tuyến ESP32-H2, micro INMP441, mạch khuếch đại MAX98357A nối loa và màn hình cảm ứng 2,8 inch. Các bo sử dụng đường nối ngắn và điểm đất chung; micro được bố trí hướng về người nói và cách loa để giảm thu lại âm thanh phát. Vị trí tương đối giữa các bộ phận là một yếu tố của điều kiện thử nghiệm vì ảnh hưởng đến nhiễu thu âm, chất lượng liên kết và khả năng thao tác. Ảnh toàn cảnh và bên trong thiết bị cung cấp căn cứ đối chiếu cấu hình đã lắp với thiết kế ở Chương 2.

> [CHÈN HÌNH 3.1: Ảnh chụp toàn cảnh thiết bị điều khiển trung tâm hoàn thiện đang hoạt động trên bàn thử nghiệm (hiển thị màn hình chính, micro thu âm và loa phát)]

> [CHÈN HÌNH 3.2: Ảnh chụp cận cảnh cấu trúc đấu nối phần cứng bên trong của thiết bị điều khiển trung tâm]

Trình tự khởi động kiểm tra màn hình, mạng Thread và âm thanh trước khi thiết lập Wi-Fi và khởi tạo các thành phần dịch vụ trực tuyến. Khi chưa có cấu hình mạng gia đình, thiết bị mở điểm phát tạm thời và hiển thị mã QR để cấu hình bằng ứng dụng ESP SoftAP. Sau khi có Wi-Fi, thiết bị đồng bộ thời gian và thiết lập kết nối ThingsBoard. Thành phần AI đám mây được khởi tạo bộ đệm, tác vụ và bộ định thời; kết nối Gemini Live API được chuẩn bị theo lượt tương tác, thay vì mặc nhiên được coi là đã sẵn sàng ngay sau khởi động. Khi kết thúc màn hình khởi động, bộ nhận dạng từ khóa được kích hoạt để chờ người dùng.

![Hình 3.3: Màn hình hiển thị mã QR và thông tin cấu hình Wi-Fi ban đầu qua ứng dụng ESP SoftAP](report_assets/reference_images/Hinh_3.3_Cau_hinh_WiFi_QR.png)

*Hình 3.3. Màn hình hiển thị mã QR và thông tin cấu hình Wi-Fi ban đầu qua ứng dụng ESP SoftAP.*

### 3.1.2. Triển khai mạng Thread Mesh

Mạng lưới không dây tại chỗ được triển khai thực tế với ba nút thiết bị đặt tại các vị trí độc lập trong phòng để kiểm chứng khả năng điều khiển và thu thập dữ liệu đa điểm. Nút công tắc thông minh ghép nối giữa bo mạch ESP32-H2 với mô đun Relay 1 kênh trực tiếp đóng ngắt tải bóng đèn thật, đi kèm đèn báo và nút nhấn bật tắt tại chỗ. Nút đèn điều sáng dùng ESP32-C6 điều chỉnh độ sáng êm và ổn định cho tải đèn LED theo phần trăm kèm nút nhấn điều khiển. Nút cảm biến môi trường gắn cảm biến nhiệt độ, độ ẩm DHT11 lên bo mạch ESP32-C6 kèm đèn báo trạng thái kết nối mạng.

> [CHÈN HÌNH 3.4: Ảnh chụp thực tế nút công tắc thông minh kết nối mô đun Relay 1 kênh đang đóng ngắt tải thử nghiệm]

> [CHÈN HÌNH 3.5: Ảnh chụp thực tế nút đèn điều sáng điều chỉnh độ sáng tải LED]

> [CHÈN HÌNH 3.6: Ảnh chụp thực tế nút cảm biến môi trường gắn cảm biến nhiệt độ, độ ẩm DHT11 và đèn trạng thái]

Sau khi nạp chương trình, thiết bị trung tâm khởi tạo mạng Thread và quản lý việc ghép nối các nút. Người dùng có thể nhấn giữ nút cấu hình trên từng thiết bị hoặc thực hiện ba chu kỳ bật, tắt nguồn đối với nút đèn điều sáng, đồng thời mở chức năng thêm thiết bị trên màn hình trung tâm. Sau khi gia nhập, các nút đăng ký dịch vụ và báo trạng thái về trung tâm.

Trong ảnh kết quả ghép nối tại Hình 3.7, bảng điều khiển ghi nhận đủ ba nút trực tuyến. Công tắc ở trạng thái bật, đèn được đặt mức sáng 17%, còn nhiệt độ và độ ẩm hiển thị lần lượt là 25,5 °C và 65%. Các giá trị này phản ánh trạng thái tại thời điểm chụp và cung cấp căn cứ đối chiếu giữa danh sách nút với thông tin hiển thị.

![Hình 3.7: Màn hình thiết bị trung tâm hiển thị trạng thái kết nối đủ ba nút mạng Thread Mesh](report_assets/reference_images/Hinh_3.7_Man_hinh_3_nut_Thread_truc_tuyen.png)

*Hình 3.7. Màn hình thiết bị trung tâm hiển thị trạng thái kết nối đủ ba nút mạng Thread Mesh.*

### 3.1.3. Triển khai giao diện điều khiển

Hai giao diện cung cấp cách quan sát cùng trạng thái ở thiết bị trung tâm và qua Internet. Các ảnh dưới đây thể hiện bố cục sản phẩm và dữ liệu đã hiển thị trong thời điểm chụp.

#### a) Giao diện trên màn hình cảm ứng TFT

Giao diện trên thiết bị trung tâm tổ chức các chức năng thành màn hình khởi động, màn hình chờ, bảng điều khiển và các hộp thoại tương tác bằng phông tiếng Việt có dấu trên nền thư viện LVGL [18]. Ở bảng điều khiển, trạng thái kết nối và dữ liệu đo được hiển thị cùng các thành phần điều khiển tải; cửa sổ ghép nối giới hạn thời gian thêm thiết bị, còn cửa sổ thoại cung cấp thao tác gửi và hủy chủ động.

![Hình 3.8: Bộ ảnh chụp thực tế các màn hình giao diện cảm ứng TFT trên thiết bị trung tâm](report_assets/reference_images/Hinh_3.8_Bo_man_hinh_TFT_thuc_te.png)

*Hình 3.8. Bộ ảnh chụp thực tế các màn hình giao diện cảm ứng TFT trên thiết bị trung tâm.*

#### b) Giao diện trên nền tảng ThingsBoard

Bảng điều khiển ThingsBoard hiển thị số đo môi trường theo chuỗi thời gian, trạng thái hiện hành và các thành phần gửi yêu cầu RPC tới công tắc hoặc đèn điều sáng [15]. Minh chứng đồng bộ trạng thái giữa tải vật lý, màn hình tại chỗ và bảng điều khiển trực tuyến được trình bày tại mục 3.3.1.

![Hình 3.9: Giao diện bảng giám sát chuỗi thời gian và điều khiển thiết bị trực tuyến trên nền tảng ThingsBoard Cloud](report_assets/reference_images/Hinh_3.9_ThingsBoard_Dashboard.png)

*Hình 3.9. Giao diện bảng giám sát chuỗi thời gian và điều khiển thiết bị trực tuyến trên nền tảng ThingsBoard Cloud.*

---

## 3.2. Xây dựng và đánh giá mô hình học máy nhận dạng từ khóa

### 3.2.1. Thu thập dữ liệu và huấn luyện mô hình

Dữ liệu hai mô hình gồm bản ghi từ micro trên thiết bị và bản ghi ngoài đã chuyển về WAV đơn kênh, 16 bit, 16 kHz. Thời lượng tập dữ liệu dùng tạo đặc trưng là 29 phút 22 giây với 3 062 cửa sổ cho mô hình đánh thức, và 29 phút 54 giây với 2 204 cửa sổ cho mô hình khẩu lệnh. Số bản ghi và số cửa sổ cần được phân biệt vì một bản ghi có thể tạo nhiều cửa sổ chồng lấn. Cấu hình MFCC và thống kê cửa sổ của hai dự án được ghi nhận tại Hình 3.10 và Hình 3.11.

![Hình 3.10: Giao diện thông số và phổ đặc trưng MFCC của hai dự án trên Edge Impulse Studio](report_assets/reference_images/Hinh_3.10_EI_MFCC_Thuc_te.png)

*Hình 3.10. Giao diện thông số và phổ đặc trưng MFCC của hai dự án trên Edge Impulse Studio.*

![Hình 3.11: Thống kê tập dữ liệu và phân cụm không gian đặc trưng của hai mô hình trên Edge Impulse Studio](report_assets/reference_images/Hinh_3.11_EI_Tap_du_lieu_va_Phan_cum.png)

*Hình 3.11. Thống kê tập dữ liệu và phân cụm không gian đặc trưng của hai mô hình trên Edge Impulse Studio.*

Hai mô hình dùng cấu hình MFCC đã phân tích ở Chương 2. Không gian đặc trưng cung cấp cách quan sát phân bố mẫu và vùng có thể chồng lấn giữa các nhãn, nhưng hình chiếu không thay thế kết quả phân loại. Các chỉ số kiểm định và ma trận nhầm lẫn được sử dụng để phân tích lỗi ở mục 3.2.2. Phiên bản lượng tử hóa được xuất thành thư viện C++ và tích hợp vào thiết bị trung tâm; cấu hình huấn luyện phải được ghi nhận cùng phiên bản xuất để có thể đối chiếu khi tái huấn luyện.

Dữ liệu gồm 1 319 mẫu cho mô hình đánh thức và 1 298 mẫu cho mô hình khẩu lệnh. Mô hình đánh thức sử dụng 1 055 mẫu huấn luyện và 264 mẫu kiểm định. Mô hình khẩu lệnh sử dụng 1 039 mẫu huấn luyện và 259 mẫu kiểm định. Số cửa sổ đặc trưng có thể lớn hơn số mẫu vì một bản ghi được chia thành nhiều cửa sổ. Bảng 3.1 giữ riêng số mẫu và tổng thời lượng cho từng nhãn.

Bảng 3.1. Thống kê phân bố dữ liệu huấn luyện và kiểm định của hai mô hình trên Edge Impulse Studio.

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

#### a) Phân chia và nguồn dữ liệu

Tập dữ liệu được thu thập từ 4 người nói gồm 3 giọng nam và 1 giọng nữ nhằm phản ánh sự khác biệt về âm sắc và cao độ giọng nói trong môi trường sử dụng thực tế. Để tăng tính đa dạng về điều kiện thu âm, các mẫu được ghi ở cả khoảng cách gần quanh 1 m lẫn khoảng cách xa hơn quanh 2 m, kết hợp hai tốc độ phát âm bình thường và nói nhanh trong không gian phòng yên tĩnh. Trong đó, nguồn thu từ điện thoại chiếm tỷ lệ gấp đôi so với bản ghi thu trực tiếp từ micro trên mạch trung tâm; toàn bộ các bản thu ngoài được chuyển đổi thống nhất về định dạng WAV 16 kHz, 16 bit, đơn kênh trước khi gán nhãn. Dữ liệu từng nhãn được phân chia thành tập huấn luyện (80%) và tập kiểm định (20%) theo cấp bản ghi, bảo đảm các cửa sổ cắt từ cùng một bản ghi nằm trọn trong cùng một tập.

#### b) Cấu hình huấn luyện và xuất mô hình

Hai mô hình được huấn luyện trên Edge Impulse Studio với cấu hình siêu tham số và tăng cường dữ liệu tổng hợp tại Bảng 3.2. Với mô hình từ khóa đánh thức, số lượng mẫu của lớp từ ngẫu nhiên lớn hơn đáng kể so với ba lớp còn lại nên cơ chế tự động cân bằng trọng số lớp (Auto-weight classes) được bật nhằm tránh thiên lệch dự đoán về lớp đa số, đồng thời bật che dải thời gian mức thấp để tăng tính bền vững khi từ khóa bị xén nhẹ ở biên cửa sổ. Ngược lại, mô hình khẩu lệnh điều khiển có phân bố mẫu giữa bốn nhãn lệnh khá đồng đều nên tắt cân bằng trọng số lớp và tăng số chu kỳ huấn luyện lên 85 với tốc độ học 0,004 để phân tách tốt hơn sáu lớp đầu ra. Sau khi huấn luyện và kiểm định, cả hai mô hình đều bật đánh giá mô hình lượng tử hóa INT8, biên dịch tĩnh qua EON Compiler và xuất thành thư viện C++ để tích hợp lên ESP32-S3 [5].

Bảng 3.2. Tham số cấu hình huấn luyện và tăng cường dữ liệu của hai mô hình trên Edge Impulse Studio.

| Tham số huấn luyện | Mô hình từ khóa đánh thức | Mô hình khẩu lệnh điều khiển |
| :--- | :--- | :--- |
| Số chu kỳ huấn luyện (epoch) | 45 | 85 |
| Tốc độ học (learning rate) | 0,003 | 0,004 |
| Trình tối ưu | Mặc định (không dùng learned optimizer) | Mặc định (không dùng learned optimizer) |
| Kích thước lô (batch size) | 32 | 32 |
| Tỷ lệ tập kiểm định | 20% | 20% |
| Tự động cân bằng trọng số lớp | Bật (Auto-weight classes) | Tắt |
| Đánh giá mô hình lượng tử hóa INT8 | Bật | Bật |
| Tăng cường dữ liệu: thêm nhiễu | Mức thấp (Low) | Mức thấp (Low) |
| Tăng cường dữ liệu: che dải thời gian | Mức thấp (Low) | Tắt (None) |
| Tăng cường dữ liệu: che dải tần số | Tắt (None) | Tắt (None) |
| Tăng cường dữ liệu: biến dạng trục thời gian | Tắt | Tắt |

### 3.2.2. Đánh giá và kiểm thử mô hình

Chất lượng phân loại của hai mô hình được ghi nhận trên tập kiểm định của Edge Impulse Studio. Ảnh kết quả thể hiện độ chính xác, hàm mất mát và ma trận nhầm lẫn; phần tài nguyên công cụ hiện có cung cấp thông tin cho mô hình đánh thức. Thử nghiệm trên ESP32-S3 được tổ chức riêng để đánh giá tác động của điều kiện thu âm và cơ chế quyết định trong ứng dụng.

![Hình 3.12: Kết quả đánh giá, ma trận nhầm lẫn và hiệu năng EON Compiler của hai mô hình trên Edge Impulse Studio](report_assets/reference_images/Hinh_3.12_EI_Ma_tran_nham_lan_va_Hieu_nang.png)

*Hình 3.12. Kết quả đánh giá, ma trận nhầm lẫn và hiệu năng EON Compiler của hai mô hình trên Edge Impulse Studio.*

Mô hình đánh thức đạt độ chính xác 94,6% trên tập kiểm định, hàm mất mát 0,26 và điểm F1 trung bình theo trọng số 0,95. Các chỉ số và ma trận nhầm lẫn tương ứng được ghi tại Hình 3.12. Hàng từ khóa mục tiêu có tỷ lệ nhận đúng 100%, trong khi vẫn có mẫu gần âm và tiếng nói khác được gán thành từ khóa. Do đó, kết quả của riêng hàng từ khóa cần đọc cùng các cột dự đoán và điểm F1 để đánh giá cả bỏ sót lẫn kích hoạt nhầm. Chưa có thí nghiệm đối chứng loại bỏ lớp gần âm để xác định riêng mức cải thiện do lớp này mang lại.

Mô hình khẩu lệnh đạt độ chính xác 95,0%, hàm mất mát 0,16 và điểm F1 trung bình theo trọng số 0,95 trên tập kiểm định. Hàng tắt công tắc có 6,3% mẫu được gán sang bật công tắc. Ma trận cho thấy hướng nhầm giữa hai nhãn, còn nguyên nhân cần kiểm tra trên bản ghi âm tương ứng. Điều kiện chấp nhận lệnh trong ứng dụng so sánh điểm lệnh với hai lớp nhiễu và câu khác. Điều kiện đó chưa trực tiếp đánh giá khoảng cách giữa hai nhãn bật và tắt.

Với bài toán phân loại đa lớp gồm $K$ lớp và ma trận nhầm lẫn $C$ (trong đó $C_{ij}$ là số mẫu thuộc lớp $i$ được dự đoán thành lớp $j$), các chỉ số kiểm định trên tập kiểm định được xác định như sau:

$$\text{Accuracy} = \frac{\sum_{i=1}^{K} C_{ii}}{\sum_{i=1}^{K}\sum_{j=1}^{K} C_{ij}}$$

$$\text{Precision}_i = \frac{\text{TP}_i}{\text{TP}_i + \text{FP}_i}, \quad \text{Recall}_i = \frac{\text{TP}_i}{\text{TP}_i + \text{FN}_i}, \quad F_{1,i} = \frac{2 \cdot \text{Precision}_i \cdot \text{Recall}_i}{\text{Precision}_i + \text{Recall}_i}$$

$$F_{1,\text{weighted}} = \frac{\sum_{i=1}^{K} n_i F_{1,i}}{\sum_{i=1}^{K} n_i}$$

trong đó $\text{TP}_i$, $\text{FP}_i$, $\text{FN}_i$ lần lượt là số mẫu dương tính đúng, dương tính giả, âm tính giả của lớp $i$, và $n_i$ là tổng số mẫu thực tế của lớp $i$. Bảng 3.3 phân biệt ba nhóm thông tin gồm chỉ số kiểm định trên dữ liệu dự án, tài nguyên do công cụ triển khai ước lượng và thời gian đo trên ESP32-S3 (đơn vị K trên ảnh công cụ giữ nguyên theo hiển thị của Edge Impulse).

Bảng 3.3. Chỉ số kiểm định và tài nguyên suy luận của hai mô hình lượng tử hóa trên thiết bị trung tâm.

| Chỉ số đánh giá | Mô hình từ khóa đánh thức | Mô hình khẩu lệnh điều khiển |
| :--- | :--- | :--- |
| Độ chính xác trên tập kiểm định | 94,6% | 95,0% |
| Giá trị hàm mất mát trên tập kiểm định | 0,26 | 0,16 |
| Chỉ số diện tích dưới đường cong ROC | 0,99 | 1,00 |
| Điểm F1 trung bình theo trọng số | 0,95 | 0,95 |
| Kích thước Tensor Arena tĩnh (INT8) | 4496 byte (xấp xỉ 4,39 KB) | 4880 byte (xấp xỉ 4,77 KB) |
| Bộ nhớ RAM đỉnh ước lượng của công cụ | 22,9 K | 23,3 K |
| Bộ nhớ flash ước lượng của công cụ | 59,2 K | 61,1 K |
| Thời gian suy luận ước lượng của công cụ | 13 ms | 13 ms |
| Thời gian trích xuất MFCC và suy luận thực đo trên ESP32-S3 | 210 ms (MFCC 103 ms, suy luận 107 ms) | 588 ms (MFCC 430 ms, suy luận 128 ms) |

Bảng 3.4. Kết quả nhận dạng trên thiết bị theo khoảng cách và điều kiện tiếng nền.

| Điều kiện thu | Khoảng cách (m) | Mức ồn nền đo được (dBA) | Số lượt đánh thức | Tỷ lệ đánh thức đúng (%) | Số lượt khẩu lệnh sau đánh thức | Tỷ lệ nhận đúng khẩu lệnh (%) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| Phòng yên tĩnh | 1 | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| Phòng yên tĩnh | 2 | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| Có tiếng ồn nền | 1 | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| Có tiếng ồn nền | 2 | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |

Phương pháp thử bố trí các khoảng cách trong cả hai điều kiện tiếng nền để tránh thay đổi đồng thời khoảng cách và độ ồn mà không có trường hợp đối chiếu. Phương tiện đo mức ồn và vị trí đặt tại micro là [BỔ SUNG]; số người nói, hướng nói và số lượt cho từng khẩu lệnh là [BỔ SUNG]. Tỷ lệ đánh thức đúng được tính trên tổng lượt đọc từ khóa có chủ đích. Tỷ lệ nhận đúng khẩu lệnh được tính trên những lượt đã mở thành công khoảng nghe lệnh; cần ghi riêng số lệnh bị nhận sai, bị từ chối và không làm tải thực hiện đúng yêu cầu. Kết quả toàn trình được xác định từ số yêu cầu làm tải đổi đúng trạng thái trên tổng số yêu cầu người dùng đã thực hiện.

Kích hoạt nhầm được đánh giá qua tần suất kích hoạt nhầm theo giờ ($\text{FA/h}$) khi thiết bị lắng nghe liên tục trong môi trường sinh hoạt mà không đọc từ khóa mục tiêu:

$$\text{FA/h} = \frac{N_{\text{FA}}}{T_{\text{obs}}}$$

trong đó $N_{\text{FA}}$ là số lần tự kích hoạt nhầm và $T_{\text{obs}}$ là tổng thời gian theo dõi (giờ). Thời gian theo dõi là [BỔ SUNG] giờ, số lần tự mở lượt là [BỔ SUNG], tương ứng [BỔ SUNG] lần mỗi giờ.

---

## 3.3. Kết quả thực nghiệm và đánh giá

### 3.3.1. Kết quả triển khai hệ thống

Các hình demo thể hiện việc tích hợp đường nhận dạng khẩu lệnh và giao diện hội thoại trên thiết bị trung tâm. Kết quả dưới đây được trình bày theo từng đường điều khiển, kèm phạm vi mà ảnh hiện có thể hiện được.

#### a) Điều khiển bằng khẩu lệnh tại chỗ

Hai lượt xử lý khẩu lệnh cục bộ có thời gian hiển thị trên giao diện lần lượt là 574 ms và 1156 ms. Ảnh kết quả được trình bày tại Hình 3.13. Trong chương trình, thời gian này được tính từ lúc bắt đầu xử lý suy luận đến thời điểm phát thông báo cho giao diện. Phạm vi đo có thể gồm nhiều lần xét cửa sổ âm thanh và bước xử lý yêu cầu. Kết quả cho thấy đường nhận dạng cục bộ đã được tích hợp với giao diện. Để xác định độ trễ đến tải vật lý cần đo thêm thời điểm nút thực sự đổi trạng thái.

Đường khẩu lệnh cục bộ không cần gọi mô hình đám mây, nhưng việc thực hiện lệnh vẫn phụ thuộc mạng Thread và nút đích. Đánh giá khi ngắt Internet phải giữ nguồn cấp và liên kết Thread, sau đó đối chiếu câu lệnh với trạng thái tải trong cùng lượt. Ảnh giao diện nhận dạng chưa đủ để xác nhận kết quả ngoại tuyến của toàn đường điều khiển; kết quả phép thử riêng được ghi nhận tại mục 3.3.2.

![Hình 3.13: Minh chứng giao diện xử lý khẩu lệnh giọng nói cục bộ tại biên kèm thời gian thực thi](report_assets/reference_images/Hinh_3.13_Demo_dieu_khien_tai_bien.png)

*Hình 3.13. Minh chứng giao diện xử lý khẩu lệnh giọng nói cục bộ tại biên kèm thời gian thực thi.*

#### b) Tương tác giọng nói qua đám mây

Các yêu cầu điều chỉnh độ sáng theo phần trăm hoặc hỏi số đo môi trường được xử lý qua phiên thoại đám mây. Thiết bị truyền tiếng nói, tiếp nhận yêu cầu gọi hàm và phát lời đáp khi nhận được dữ liệu âm thanh phản hồi. Cửa sổ thoại trong lượt tương tác tại Hình 3.14 ghi nhận trạng thái phát lời đáp trên giao diện.

Nút gửi cho phép người dùng kết thúc câu chủ động khi tiếng nền làm quá trình xác định khoảng im lặng kéo dài. Trong cùng cửa sổ, thao tác hủy kết thúc lượt tương tác hiện hành. Tùy chọn phản hồi bằng giọng nói cho phép thay đổi cách xác nhận thao tác, còn trạng thái công tắc và đèn tiếp tục được quản lý qua đường điều khiển thiết bị.

![Hình 3.14: Giao diện cửa sổ thoại khi hệ thống nhận và phát phản hồi từ Gemini Live API](report_assets/reference_images/Hinh_3.14_Demo_Gemini_Live_API.png)

*Hình 3.14. Giao diện cửa sổ thoại khi hệ thống nhận và phát phản hồi từ Gemini Live API.*

#### c) Đồng bộ trạng thái thiết bị

Phần mềm tiếp nhận yêu cầu từ màn hình và ThingsBoard, đồng thời nhận thông tin thay đổi do nút vật lý gửi về. Phản hồi xác nhận từ nút được dùng để cập nhật trạng thái hiển thị đồng nhất trên cả tải thực tế, màn hình trung tâm và bảng điều khiển trực tuyến.

> [CHÈN HÌNH 3.15: Ảnh chụp demo đồng bộ trạng thái hai chiều giữa màn hình TFT tại chỗ, nút nhấn vật lý trên mạch và bảng điều khiển từ xa ThingsBoard Cloud]

### 3.3.2. Đánh giá hiệu năng hệ thống

Đánh giá toàn hệ thống xét ba nhóm chỉ tiêu gồm thời gian phản hồi đến tải, tài nguyên bộ nhớ trên thiết bị trung tâm và khả năng duy trì liên lạc khi điều kiện kết nối thay đổi. Những ô chưa có kết quả đo được đánh dấu [BỔ SUNG].

#### a) Thời gian phản hồi đến tải

Độ trễ toàn trình $T_{\text{E2E}}$ của mỗi lượt điều khiển được xác định theo hiệu thời điểm giữa mốc tải thực sự đổi trạng thái ($t_{\text{load}}$) và mốc bắt đầu phát yêu cầu ($t_{\text{start}}$, tính từ lúc dứt câu đối với giọng nói hoặc lúc bấm nút điều khiển trên ThingsBoard):

$$T_{\text{E2E}} = t_{\text{load}} - t_{\text{start}}$$

> [CHÈN HÌNH 3.16: Ảnh bố trí đo độ trễ trên mô hình thực tế và kết quả của cùng lượt thử; thể hiện thiết bị trung tâm, nút Thread, tải thử, phương tiện ghi nhận thời gian cùng mốc bắt đầu và mốc tải đổi trạng thái.]

Phương tiện ghi nhận thời gian, độ phân giải và sai số xác định mốc là [BỔ SUNG]; số lượt lặp cho mỗi đường điều khiển là [BỔ SUNG].

Bảng 3.5. Kết quả đo độ trễ theo từng đường điều khiển.

| Đường điều khiển | Số lượt thử | Số lượt thành công | Độ trễ trung bình đến tải (ms) | Trung vị (ms) | Nhỏ nhất (ms) | Lớn nhất (ms) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| Khẩu lệnh tại biên | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| Thoại đám mây, thiết lập phiên mới | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| Thoại đám mây, sử dụng lại phiên | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| Điều khiển qua ThingsBoard | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |

Thống kê độ trễ tính trên các lượt thành công, còn các lượt thất bại hoặc hết thời gian chờ được ghi riêng nguyên nhân. Với hội thoại, số lượt đo thời điểm bắt đầu phát lời đáp là [BỔ SUNG], thời gian trung bình là [BỔ SUNG] ms và khoảng nhỏ nhất đến lớn nhất là [BỔ SUNG] ms đến [BỔ SUNG] ms. Hai giá trị 574 ms và 1156 ms trên giao diện ở mục 3.3.1 là thời gian xử lý ứng dụng, không đưa vào cột độ trễ đến tải.

#### b) Tài nguyên bộ nhớ và vận hành liên tục

Bộ nhớ được theo dõi ở trạng thái chờ, trong nhiều lượt thoại và sau khi lượt thoại kết thúc nhằm đánh giá dung lượng trống còn lại, mức thấp nhất trong lượt đo và khối nhớ liên tục lớn nhất. Thời gian vận hành liên tục, chu kỳ lấy số liệu và số lượt thoại lần lượt là [BỔ SUNG], [BỔ SUNG] và [BỔ SUNG].

Bảng 3.6. Kết quả theo dõi bộ nhớ trên thiết bị trung tâm.

| Điều kiện vận hành | Thời gian theo dõi | SRAM nội trống cuối lượt (KB) | SRAM nội trống thấp nhất (KB) | Khối SRAM nội trống lớn nhất cuối lượt (KB) | PSRAM trống cuối lượt (KB) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| Chờ, duy trì ba nút Thread và ThingsBoard | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| Lặp nhiều lượt thoại và cập nhật giao diện | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| Trở về chờ sau chuỗi lượt thoại | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |

Các số liệu được lấy với quy ước 1 KB bằng 1 024 byte. Số lần khởi động lại ngoài dự kiến và số lượt không hoàn tất trong thời gian theo dõi lần lượt là [BỔ SUNG] và [BỔ SUNG].

#### c) Truyền tin và khả năng phục hồi

Độ tin cậy điều khiển được đánh giá bằng tỷ lệ lượt đạt đúng trạng thái tải ($R_{\text{succ}}$) trên tổng số lượt thử ($N_{\text{total}}$):

$$R_{\text{succ}} = \frac{N_{\text{ok}}}{N_{\text{total}}} \times 100\%$$

trong đó $N_{\text{ok}}$ là số lượt làm tải đạt đúng trạng thái yêu cầu.

Bảng 3.7. Kết quả điều khiển và khôi phục liên lạc trong mô hình thử nghiệm.

| Điều kiện đánh giá | Số lượt thử | Số lượt đạt yêu cầu | Tỷ lệ đạt yêu cầu (%) | Thời gian phát hiện hoặc phục hồi trung bình (s) |
| :--- | :--- | :--- | :--- | :--- |
| Điều khiển tải qua Thread khi mạng hoạt động bình thường | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | Không áp dụng |
| Khẩu lệnh tại chỗ khi ngắt Internet | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | Không áp dụng |
| Phát hiện nút bị ngắt nguồn | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| Nút kết nối lại sau khi được cấp nguồn | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |
| ThingsBoard kết nối lại và nhận trạng thái hiện hành | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] | [BỔ SUNG] |

![Hình 3.17: Minh chứng điều khiển thiết bị bằng khẩu lệnh tại biên khi thiết bị trung tâm mất kết nối Wi-Fi](report_assets/reference_images/Hinh_3.17_Demo_dieu_khien_khi_mat_mang.png)

*Hình 3.17. Minh chứng điều khiển thiết bị bằng khẩu lệnh tại biên khi thiết bị trung tâm mất kết nối Wi-Fi.*

Thời gian phát hiện nút mất nguồn tính từ thời điểm ngắt nguồn đến khi giao diện xác nhận ngoại tuyến; thời gian nút kết nối lại tính từ lúc cấp nguồn đến khi trung tâm nhận được bản tin mới và thực hiện được yêu cầu kiểm tra. Hình 3.18 ghi nhận trạng thái thiết bị trên màn hình trung tâm khi các nút đang trực tuyến (Mạng: 2/3) và khi chuyển sang ngoại tuyến (Offline, Mạng: 0/3).

![Hình 3.18: Trạng thái các nút mạng Thread trên giao diện thiết bị trung tâm khi trực tuyến và khi ngoại tuyến](report_assets/reference_images/Hinh_3.18_Cap_nhat_trang_thai_truc_tuyen_ngoai_tuyen.png)

*Hình 3.18. Trạng thái các nút mạng Thread trên giao diện thiết bị trung tâm khi trực tuyến và khi ngoại tuyến.*

### 3.3.3. Đánh giá tổng quan và hướng phát triển

#### a) Kết quả đạt được

Hệ thống đã tích hợp hoàn chỉnh thiết bị điều khiển trung tâm ESP32-S3 kèm mạch vô tuyến ESP32-H2, ba nút mạng Thread Mesh (công tắc, đèn điều sáng, cảm biến môi trường), hai mô hình nhận dạng giọng nói tại biên (đạt độ chính xác kiểm định 94,6% và 95,0%), giao diện cảm ứng LVGL tiếng Việt và hai dịch vụ trực tuyến gồm Gemini Live API cùng ThingsBoard Cloud. Các thành phần hoạt động đồng bộ theo cơ chế quản lý trạng thái tập trung, duy trì được khả năng điều khiển khẩu lệnh cục bộ khi không có kết nối Internet.

#### b) Hạn chế hiện tại

Một số giới hạn của mô hình hiện tại cần tiếp tục hoàn thiện và bổ sung số liệu kiểm chứng gồm:
- Thiết bị trung tâm chỉ sử dụng một micro đơn hướng nên tầm thu âm còn hạn chế khi người dùng đứng xa hoặc có hội thoại xen ngang trong phòng.
- Tập khẩu lệnh tại biên giới hạn ở bốn thao tác cơ bản và chưa phân biệt nhiều thiết bị cùng loại theo từng phòng; đồng thời điều kiện chấp nhận lệnh mới chỉ so sánh khoảng cách điểm với lớp nhiễu và câu khác mà chưa đánh giá trực tiếp khoảng cách giữa cặp lệnh bật và tắt.
- Kênh MQTT kết nối tới ThingsBoard Cloud hiện sử dụng TCP thuần, chưa bật mã hóa TLS cho đường truyền đám mây này.
- Cảm biến DHT11 phục vụ mục đích mô hình thử nghiệm, cần đối chiếu với thiết bị chuẩn nếu mở rộng sang bài toán đo lường chính xác cao.
- Các phép đo định lượng về độ trễ toàn trình đến tải, tần suất kích hoạt nhầm theo giờ khi nghe liên tục, độ ổn định bộ nhớ dài hạn và phục hồi đa chặng khi ngắt nút trung gian đang được đánh dấu bổ sung ở các bảng thực nghiệm.

#### c) Hướng phát triển tiếp theo

Trong hướng phát triển tiếp theo, thiết bị trung tâm có thể mở rộng lên cụm hai hoặc bốn micro kết hợp thuật toán lọc khử vọng và định hướng nguồn âm để tăng tầm thu xa, nâng cấp cảm biến sang dòng độ chính xác cao hơn như SHT30 hoặc BME280, cấu hình TLS cho kênh MQTT ThingsBoard, bổ sung cập nhật phần mềm từ xa qua mạng OTA cho các nút thiết bị và tích hợp thêm lớp tương thích chuẩn Matter trên chính nền mạng Thread Mesh sẵn có.

---

## 3.4. Kết luận chương 3

Chương 3 đã trình bày cấu hình sản phẩm, kết quả kiểm định hai mô hình và các minh chứng giao diện hiện có. Độ chính xác kiểm định đạt 94,6% và 95,0% tương ứng với hai nhiệm vụ nhận dạng. Hai lượt khẩu lệnh trên giao diện ghi nhận thời gian xử lý ứng dụng, còn phép đo đến khi tải thực sự đổi trạng thái cần được bổ sung. Các kết quả này là cơ sở để tiếp tục hoàn thiện đánh giá trên thiết bị ở nhiều khoảng cách, điều kiện nhiễu và thời gian vận hành.

---

# TÀI LIỆU THAM KHẢO

1. ITU-T, *Recommendation Y.2060: Overview of the Internet of things*, International Telecommunication Union, 2012.

2. P. P. Ray, "A survey on Internet of Things architectures," *Journal of King Saud University - Computer and Information Sciences*, vol. 30, no. 3, pp. 291–319, 2018.

3. P. Warden and D. Situnayake, *TinyML: Machine Learning with TensorFlow Lite on Arduino and Ultra-Low-Power Microcontrollers*, O'Reilly Media, 2019.

4. B. Jacob et al., "Quantization and Training of Neural Networks for Efficient Integer-Arithmetic-Only Inference," in *Proc. IEEE/CVF Conference on Computer Vision and Pattern Recognition (CVPR)*, 2018.

5. Edge Impulse Inc., *EON Compiler & Audio MFCC Documentation*. [Tài liệu trực tuyến](https://docs.edgeimpulse.com/docs/edge-impulse-studio/deployment/eon-compiler)

6. Espressif Systems, *ESP32-S3, ESP32-H2 & ESP32-C6 Series Datasheets and Technical Reference Manuals*, Espressif Systems, 2024.

7. Espressif Systems, *ESP-SR Speech Recognition Framework Documentation (AFE, WakeNet, MultiNet)*. [Tài liệu trực tuyến](https://docs.espressif.com/projects/esp-sr/en/latest/)

8. A. V. Oppenheim and R. W. Schafer, *Discrete-Time Signal Processing*, 3rd ed., Prentice Hall, 2009.

9. Y. Zhang, N. Suda, L. Lai, and V. Chandra, "Hello Edge: Keyword Spotting on Microcontrollers," *arXiv preprint arXiv:1711.07128*, 2017.

10. S. Davis and P. Mermelstein, "Comparison of parametric representations for monosyllabic word recognition in continuously spoken sentences," *IEEE Transactions on Acoustics, Speech, and Signal Processing*, vol. 28, no. 4, pp. 357–366, 1980.

11. R. Fielding, M. Nottingham, and J. Reschke, *RFC 9110: HTTP Semantics*, Internet Engineering Task Force (IETF), 2022.

12. OASIS Standard, *MQTT Version 5.0 / Version 3.1.1*, OASIS Open. [Tài liệu trực tuyến](https://docs.oasis-open.org/mqtt/mqtt/v5.0/mqtt-v5.0.html)

13. I. Fette and A. Melnikov, *RFC 6455: The WebSocket Protocol*, Internet Engineering Task Force (IETF), 2011.

14. Google AI for Developers, *Multimodal Live API (BidiGenerateContent) & Function Calling Documentation*. [Tài liệu trực tuyến](https://ai.google.dev/api/live)

15. ThingsBoard Inc., *ThingsBoard Platform Architecture, MQTT API & RPC Guide*. [Tài liệu trực tuyến](https://thingsboard.io/docs/reference/architecture/)

16. TDK InvenSense, *INMP441 Omnidirectional Microphone with Bottom Port and I2S Digital Output Datasheet*, 2014.

17. Analog Devices / Maxim Integrated, *MAX98357A/MAX98357B Tiny, Low-Cost, PCM Class D Amplifier Datasheet*, 2019.

18. LVGL LLC, *LVGL v8.3 Official Documentation*. [Tài liệu trực tuyến](https://docs.lvgl.io/8.3/)

19. Thread Group & Google OpenThread, *Thread Specification Overview, OpenThread Primer & Border Router Documentation*. [Tài liệu trực tuyến](https://openthread.io/)

20. IEEE Computer Society, *IEEE Std 802.15.4-2015: IEEE Standard for Low-Rate Wireless Networks*, IEEE, 2016.

21. G. Montenegro, N. Kushalnagar, J. Hui, and D. Culler, *RFC 4944 & RFC 6282: Transmission and Compression of IPv6 Packets over IEEE 802.15.4 Networks*, IETF, 2007–2011.

22. Z. Shelby, K. Hartke, and C. Bormann, *RFC 7252: The Constrained Application Protocol (CoAP)*, Internet Engineering Task Force (IETF), 2014.

23. Sitronix Technology Corp., *ST7789V TFT Controller Datasheet*, Sitronix Technology Corp., 2017.

24. Shenzhen XPTek Technology Co., Ltd., *XPT2046 Touch Screen Controller Datasheet*, Shenzhen XPTek, 2007.

25. Aosong Electronics Co., Ltd., *DHT11 Humidity & Temperature Sensor Datasheet*, Aosong Electronics, 2018.

26. Espressif Systems, *FreeRTOS trong ESP-IDF v5.4.3*. [Tài liệu trực tuyến](https://docs.espressif.com/projects/esp-idf/en/v5.4.3/esp32s3/api-reference/system/freertos_idf.html).
