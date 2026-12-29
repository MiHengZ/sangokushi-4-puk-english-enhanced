"""FONT.S4 custom characters EB9F.. -> Unicode (read off the glyphs, checked against name readings)."""
CH = '瓚昱彧郃蒯蔡傕邕汜詡鄧兗龐繇邈騭畯闞玠顗邢歆闓禕譙琬郝琮伷褚璜郿邳琦淄珩幵璝翟彤琬釭涪涇禺鄴磾羨鄱莒綝諶惲昕琪笮祜蕤璜毌畯瓘靚琰頎雝瑶龔眭酈怭愷嘏豨夔璆敞毗土宓珝禕顒璪靳甯蹋滎沅蒺玘俅'
MAP = {0xeb9f+i: c for i, c in enumerate(CH)}
def dec(b):
    s = ''; i = 0
    while i < len(b):
        if b[i] >= 0x81 and not 0xa1 <= b[i] <= 0xdf:
            w = b[i]*256+b[i+1]; s += MAP.get(w) or b[i:i+2].decode('cp932', 'replace'); i += 2
        else: s += bytes([b[i]]).decode('cp932'); i += 1
    return s
