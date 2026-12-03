package vn.nguyenxuanthong.nxtdesk
import org.junit.Test
import org.junit.Assert.*
class ParsingTest {
 @Test fun wardWithoutStreet(){assertEquals("Linh Xuân, Thủ Đức, TP.HCM",AddressLabels.compose("Phường Linh Xuân","Thành phố Thủ Đức","Thành phố Hồ Chí Minh"));assertEquals("Linh Trung, Thủ Đức, TP.HCM",AddressLabels.compose("Linh Trung","Thủ Đức","Ho Chi Minh City"))}
 @Test fun noInventedArea(){assertEquals("TP.HCM",AddressLabels.compose("","","Hồ Chí Minh"));assertEquals("Thủ Đức, TP.HCM",AddressLabels.compose("Thủ Đức","Thủ Đức","TP.HCM"))}
 @Test fun voipCallerIdentity(){assertEquals("Thông Nguyễn",CallNames.name("Thông Nguyễn","","Messenger","Cuộc gọi đến","Messenger"));assertEquals("Thông Nguyễn",CallNames.name("","","Thông Nguyễn đang gọi cho bạn","Nhấn để trả lời","Messenger"));assertEquals("An",CallNames.name("","An","Zalo","Cuộc gọi video","Zalo"));assertEquals("Người gọi trên Messenger",CallNames.name("","","Messenger","Nhấn để trả lời","Messenger"))}
}
