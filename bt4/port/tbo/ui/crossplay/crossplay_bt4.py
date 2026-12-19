"""BT4 Online — Modo CROSSPLAY (Design Exclusivo 'Dual Dimension: Celular × PC').

- Tela principal: Trunks BEM PERTO DA TELA (enquadramento close-up TRUNKS_MAIN da coxa/cintura pra cima),
  com o modo CROSSPLAY em destaque no menu principal.
- Telas internas (02 a 07): arquitetura visual 100% NOVA e ÚNICA para o CrossPlay:
  * Divisões diagonais de energia Ciano (Celular/Android) × Dourado/Laranja (PC)
  * Painéis chanfrados futuristas estilo Scouter / Portal Temporal
  * Ícones vetoriais próprios de Smartphone e Monitor PC
  * Bento Grid no Hub, Split Diagonal na Partida Rápida, Ponte Orbital na Busca,
    Cartão-Passe Holográfico no Criar Sala, Terminal de Portal X no Entrar,
    e Arena Frente-a-Frente (Equipe 1 VS Equipe 2) no Lobby.
"""
import os, sys, math
from PIL import Image, ImageDraw, ImageFilter

sys.path.insert(0, '/home/lawliet/Projetos-Recomp/previas-tagteam')
sys.path.insert(0, '/home/lawliet/Projetos-Recomp/previas-tagteam/nova-tela')
sys.path.insert(0, '/home/lawliet/Projetos-Recomp/previas-bt4/online-bt4')

import nova_tela as NT
import tagteam_menus as _kit
from tagteam_menus import (W, H, S, P, Pic, rr_grad, poly_grad, glow_rr, glow_poly, shadow, text, tw,
                           grad_text, mode_icon, vgrad, hgrad)
from nova_tela import (left_shade, glass, gold_plate, disc, bottom_bar, chip, dust, place_trunks,
                       NAVY, NAVY2, GOLD, GOLD2, WHITE)
from online_bt4 import logo, row, SOFT

HERE = os.path.dirname(os.path.abspath(__file__))
_kit.OUT = HERE + '/'
NT.TRUNKS = '/home/lawliet/Projetos-Recomp/previas-bt4/online-bt4/template-aprovado-2026-11-20/trunks/2x'
HUB_BG = '/home/lawliet/Projetos-Recomp/previas-bt4/online-bt4/template-aprovado-2026-11-20/regulus-arquivos-novos/hub_bg.png'

# Enquadramento CLOSE-UP do Trunks (bem perto da tela, igual ao TRUNKS_MAIN aprovado!)
TRUNKS_CLOSE = dict(cx=1620, feet=24 + 2380, height=2380)

# Paleta exclusiva Dual Dimension (Celular × PC)
CY_BRIGHT = (70, 245, 220)
CY_MID = (18, 195, 175)
CY_DARK = (10, 72, 84)
PC_BRIGHT = (255, 224, 105)
PC_MID = (245, 165, 38)
PC_DARK = (120, 62, 14)
DEEP_BG = (8, 13, 30)
PANEL_TOP = (22, 34, 68)
PANEL_BOT = (11, 18, 40)

MAIN_MODES = [
    ('PARTIDA RÁPIDA', ['1 CONTRA 1 OU EQUIPES', 'RIVAL PERTO DE VOCÊ'], 'ffa'),
    ('CROSSPLAY', ['CELULAR VS PC · RÁPIDA', 'SALAS E LOBBIES LIVRES', 'SERVIDOR DEDICADO'], 'online'),
    ('RANQUEADA', ['TEMPORADA SEMANAL', 'PONTOS ELO'], 'cup'),
    ('CRIAR SALA', ['VOCÊ É O ANFITRIÃO', 'CÓDIGO DE 6 LETRAS'], 'team'),
    ('ENTRAR NUMA SALA', ['CÓDIGO OU ENDEREÇO'], 'online'),
    ('TORNEIO ONLINE', ['CHAVEAMENTO', 'ATÉ 8 JOGADORES'], 'gauntlet'),
    ('PERFIL E TOP', ['CARTÃO DO JOGADOR', 'MEDALHAS'], 'train'),
    ('AJUSTES ONLINE', ['REGIÃO', 'ROLLBACK', 'NOME'], 'gear'),
]


# ---------------------------------------------------------------- helpers gráficos exclusivos CrossPlay
def background(dim=0.0, blur=0):
    im = Image.open(HUB_BG).convert('RGBA').resize((W * S, H * S), Image.LANCZOS)
    if blur:
        im = im.filter(ImageFilter.GaussianBlur(blur * S))
    pic = Pic()
    pic.im.alpha_composite(im)
    if dim:
        pic.put(Image.new('RGBA', (W * S, H * S), (6, 10, 26, int(255 * dim))))
    return pic


def crossplay_bg(split=False, shift_x=0):
    """Fundo exclusivo Dual Dimension: Máquina do Tempo do Trunks desfocada + fenda diagonal Ciano × Dourado."""
    pic = background(0.36, 5)
    # Brilho ciano à esquerda (Android) e dourado/âmbar à direita (PC)
    g_left = hgrad(int(W * 0.65 * S), H * S, [(0, (12, 165, 155, 90)), (0.55, (10, 95, 120, 35)), (1, (0, 0, 0, 0))])
    l = pic.layer(); l.paste(g_left, (0, 0)); pic.put(l)
    g_right = hgrad(int(W * 0.65 * S), H * S, [(0, (0, 0, 0, 0)), (0.45, (185, 105, 18, 35)), (1, (245, 155, 25, 95))])
    l = pic.layer(); l.paste(g_right, (int(W * 0.35 * S), 0)); pic.put(l)

    # Grade holográfica sutil no fundo
    l = pic.layer(); d = pic.d(l)
    for gx in range(0, W, 120):
        d.line(P(gx, 0, gx, H), fill=(180, 225, 255, 14), width=1 * S)
    for gy in range(0, H, 120):
        d.line(P(0, gy, W, gy), fill=(180, 225, 255, 14), width=1 * S)
    # Faixa diagonal energética (fenda CrossPlay)
    cx = W // 2 + shift_x
    if split:
        d.polygon(P(cx + 150, 0, cx + 195, 0, cx - 150, H, cx - 195, H), fill=(255, 255, 255, 18))
        d.line(P(cx + 172, 0, cx - 172, H), fill=CY_BRIGHT + (165,), width=4 * S)
        d.line(P(cx + 180, 0, cx - 164, H), fill=PC_BRIGHT + (185,), width=4 * S)
    else:
        d.line(P(W - 420, 0, W - 760, H), fill=CY_BRIGHT + (65,), width=3 * S)
        d.line(P(W - 404, 0, W - 744, H), fill=PC_BRIGHT + (75,), width=3 * S)
    pic.put(l)
    dust(pic, 0.8, 17, 16)
    return pic


def chamfer_pts(x0, y0, x1, y1, c=34):
    """Polígono chanfrado futurista (cantos superiores-direito e inferiores-esquerdo cortados em 45°)."""
    return [(x0, y0), (x1 - c, y0), (x1, y0 + c), (x1, y1), (x0 + c, y1), (x0, y1 - c)]


def tech_panel(pic, box, c=34, accent=None, alpha=215, fill_grad=None):
    """Painel chanfrado exclusivo CrossPlay com linha de brilho superior e borda energética."""
    x0, y0, x1, y1 = box
    pts_c = chamfer_pts(x0, y0, x1, y1, c)
    if accent is not None:
        glow_poly(pic, pts_c, accent[:3] + (85,), 18)
    fg = fill_grad or [(0, PANEL_TOP + (alpha,)), (1, PANEL_BOT + (min(255, alpha + 18),))]
    border = (accent[:3] + (235,)) if accent is not None else (175, 215, 255, 105)
    poly_grad(pic, pts_c, fg, border, 3)
    # Filete luminoso no topo esquerdo
    l = pic.layer(); d = pic.d(l)
    bar_c = accent[:3] if accent is not None else CY_BRIGHT
    d.line(P(x0 + 18, y0 + 2, min(x0 + 260, x1 - c - 10), y0 + 2), fill=bar_c + (255,), width=5 * S)
    pic.put(l)


def icon_phone(pic, cx, cy, size, col=CY_BRIGHT):
    """Ícone vetorial de Smartphone (Android)."""
    w = size * 0.58; h = size
    x0, y0, x1, y1 = cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2
    l = pic.layer(); d = pic.d(l)
    d.rounded_rectangle(P(x0, y0, x1, y1), int(size * 0.14 * S), fill=(10, 32, 42, 235), outline=col + (255,), width=int(max(3, size * 0.065) * S))
    pad = size * 0.08
    d.rounded_rectangle(P(x0 + pad, y0 + size * 0.13, x1 - pad, y1 - size * 0.17), int(size * 0.06 * S), fill=col + (65,))
    # Barra home inferior
    d.line(P(cx - w * 0.22, y1 - size * 0.085, cx + w * 0.22, y1 - size * 0.085), fill=col + (240,), width=int(max(2, size * 0.045) * S))
    # Alto-falante superior
    d.line(P(cx - w * 0.14, y0 + size * 0.065, cx + w * 0.14, y0 + size * 0.065), fill=col + (200,), width=int(max(2, size * 0.035) * S))
    pic.put(l)


def icon_pc(pic, cx, cy, size, col=PC_BRIGHT):
    """Ícone vetorial de Monitor/Desktop (PC)."""
    w = size * 1.05; h = size * 0.72
    x0, y0, x1, y1 = cx - w / 2, cy - size * 0.48, cx + w / 2, cy - size * 0.48 + h
    l = pic.layer(); d = pic.d(l)
    lw = int(max(3, size * 0.065) * S)
    d.rounded_rectangle(P(x0, y0, x1, y1), int(size * 0.1 * S), fill=(36, 26, 12, 235), outline=col + (255,), width=lw)
    pad = size * 0.08
    d.rounded_rectangle(P(x0 + pad, y0 + pad, x1 - pad, y1 - pad), int(size * 0.04 * S), fill=col + (65,))
    # Pescoço e base
    d.rectangle(P(cx - size * 0.09, y1, cx + size * 0.09, y1 + size * 0.17), fill=col + (240,))
    d.rounded_rectangle(P(cx - size * 0.32, y1 + size * 0.15, cx + size * 0.32, y1 + size * 0.24), int(size * 0.04 * S), fill=col + (255,))
    pic.put(l)


def plat_pill(pic, x, y, platform, size=22):
    """Tag chanfrada de plataforma (ANDROID ciano ou PC dourado)."""
    is_pc = platform.upper() == 'PC'
    label = 'PC' if is_pc else 'ANDROID'
    w = max(tw(label, 'kanit', size) + 34, 82 if is_pc else 142)
    h = size * 1.68
    c0 = PC_BRIGHT if is_pc else CY_BRIGHT
    c1 = PC_MID if is_pc else CY_MID
    fg = NAVY if is_pc else (6, 26, 30)
    poly_grad(pic, chamfer_pts(x, y - h / 2, x + w, y + h / 2, 10), [(0, c0 + (255,)), (1, c1 + (255,))], (255, 255, 255, 210), 2)
    text(pic, (x + w / 2, y + 1), label, 'kanit', size, fg + (255,), 'mm')
    return w


def crossplay_header(pic, title, subtitle, right_tag='SERVIDOR DEDICADO · BT4-CROSSPLAY'):
    """Cabeçalho exclusivo do modo CrossPlay: selo duplo Ciano×Dourado + título chanfrado + badge de servidor."""
    # Selo compacto BT4 × CROSSPLAY
    x, y = 80, 44
    poly_grad(pic, chamfer_pts(x, y, x + 220, y + 66, 16), [(0, CY_BRIGHT + (255,)), (1, CY_MID + (255,))], (255, 255, 255, 220), 2)
    text(pic, (x + 110, y + 34), 'BT4', 'kanit', 36, NAVY + (255,), 'mm')
    poly_grad(pic, chamfer_pts(x + 206, y, x + 520, y + 66, 16), [(0, PC_BRIGHT + (255,)), (1, PC_MID + (255,))], (255, 255, 255, 220), 2)
    text(pic, (x + 364, y + 34), 'CROSSPLAY', 'kanit', 36, NAVY + (255,), 'mm')

    # Título principal da tela
    text(pic, (84, 152), subtitle, 'chak', 26, CY_BRIGHT + (235,), 'lm', spacing=3)
    grad_text(pic, (80, 214), title, 'kanit', 78, [(0, WHITE + (255,)), (0.65, (235, 244, 255, 255)), (1, PC_BRIGHT + (255,))], 'lm', 3, NAVY + (255,), 4)

    # Indicador de servidor dedicado à direita
    if right_tag:
        rw = tw(right_tag, 'chak', 24) + 128
        rx = W - 80 - rw
        tech_panel(pic, (rx, 48, W - 80, 108), c=16, accent=CY_BRIGHT, alpha=195)
        l = pic.layer(); pic.d(l).ellipse(P(rx + 22, 69, rx + 40, 87), fill=(80, 255, 165, 255)); pic.put(l)
        text(pic, (rx + 54, 78), right_tag, 'chak', 24, WHITE + (245,), 'lm', spacing=1)


def ping_bars(pic, x, y, ms, col=(90, 245, 165)):
    """Barras de sinal de ping (estilo competitivo)."""
    bars = 4 if ms < 50 else (3 if ms < 80 else 2)
    l = pic.layer(); d = pic.d(l)
    for b in range(4):
        bh = 10 + b * 7
        bx = x + b * 11
        fill = col + (255,) if b < bars else (255, 255, 255, 55)
        d.rectangle(P(bx, y + 18 - bh, bx + 7, y + 18), fill=fill)
    pic.put(l)


# ---------------------------------------------------------------- 1. Tela Principal (Trunks PERTO + CrossPlay)
def draw_main_ui(pic, sel=1):
    left_shade(pic, 1420, 225)
    logo(pic)
    x0, y0, rowh, gap = 80, 252, 98, 11
    for i, (name, rules, ic) in enumerate(MAIN_MODES):
        y = y0 + i * (rowh + gap)
        lit = (i == sel)
        box = (x0, y, x0 + 1040 + (50 if lit else 0), y + rowh)
        row(pic, box, lit, name, ic, 58)
        if name == 'CROSSPLAY':
            bx = box[2] - (325 if lit else 285)
            tag_bg = [(0, NAVY2 + (240,)), (1, NAVY + (240,))] if lit else [(0, CY_BRIGHT + (235,)), (1, CY_MID + (235,))]
            tag_fg = CY_BRIGHT if lit else NAVY
            poly_grad(pic, chamfer_pts(bx, y + 23, bx + 230, y + rowh - 23, 12), tag_bg, (255, 255, 255, 175), 2)
            text(pic, (bx + 115, y + rowh / 2), 'CELULAR × PC', 'kanit', 25, tag_fg + (255,), 'mm')
    y_chips = y0 + len(MAIN_MODES) * (rowh + gap) + 4
    x = x0
    for idx, r in enumerate(MAIN_MODES[sel][1]):
        x += chip(pic, x, y_chips + 24, r, 25, gold=(idx == 0)) + 14
    bottom_bar(pic, [('x', 'Entrar'), ('t', 'Voltar'), ('select', 'Mudar nome')])


def place_trunks_fixed(pic, frame, cx=1620, feet=24 + 2380, height=2380):
    """Cola o Trunks usando o canvas fixo do recorte (sem getbbox dinâmico), garantindo 0 tremor."""
    if frame is None:
        return
    k = height / frame.height
    fr = frame.resize((int(frame.width * k * S), int(frame.height * k * S)), Image.LANCZOS)
    l = pic.layer()
    l.paste(fr, (int(cx * S - fr.width / 2), int(feet * S - fr.height)), fr)
    pic.put(l)


def s1_principal_crossplay():
    pic = background()
    dust(pic, 1.3)
    place_trunks_fixed(pic, NT.trunks_frame(0), **TRUNKS_CLOSE)
    draw_main_ui(pic, sel=1)
    pic.save('01-principal-com-crossplay.png')


def s1_principal_animada(seconds=2.5, fps=16, out_w=1100):
    """Tela principal animada: Trunks com animação fluida (cabelo/faixa) e corpo 100% estável (ZERO tremor) + poeira no fundo."""
    small = (out_w, int(out_w * H / W))
    scale = out_w / W
    base = background()
    ui = Pic((0, 0, 0, 0))
    draw_main_ui(ui, sel=1)
    bg_small = base.im.resize(small, Image.LANCZOS)
    ui_small = ui.im.resize(small, Image.LANCZOS)

    # Coordenadas fixas do Trunks no tamanho final (sem getbbox dinâmico -> ZERO tremor!)
    cx, feet, hh = TRUNKS_CLOSE['cx'], TRUNKS_CLOSE['feet'], TRUNKS_CLOSE['height']
    f0 = NT.trunks_frame(0)
    tw_s = round(f0.width * (hh / f0.height) * scale)
    th_s = round(hh * scale)
    px_s = round(cx * scale - tw_s / 2)
    py_s = round(feet * scale - th_s)

    frames = []
    n = int(seconds * fps)
    for f in range(n):
        t = f / fps
        p = Pic((0, 0, 0, 0))
        dust(p, t)
        frame = bg_small.copy()
        frame.alpha_composite(p.im.resize(small, Image.BILINEAR))
        tr = NT.trunks_frame(f * 2).resize((tw_s, th_s), Image.LANCZOS)
        frame.alpha_composite(tr, (px_s, py_s))
        frame.alpha_composite(ui_small)
        frames.append(frame.convert('RGB'))
    out_path = os.path.join(HERE, '01-principal-crossplay-animada.webp')
    frames[0].save(out_path, save_all=True, append_images=frames[1:], duration=int(1000 / fps), loop=0, quality=86, method=4)
    print('ok 01-principal-crossplay-animada.webp (estabilizado)')


# ---------------------------------------------------------------- 2. Hub CrossPlay (Bento Grid + Trunks Close-Up!)
def s2_crossplay_hub():
    pic = crossplay_bg(split=False)
    # Trunks BEM PERTO no lado direito integrando o portal do CrossPlay!
    place_trunks(pic, NT.trunks_frame(12), cx=2180, feet=24 + 2260, height=2260)
    # Sombra suave atrás do menu esquerdo para leitura perfeita
    left_shade(pic, 1850, 175)
    crossplay_header(pic, 'CENTRAL CROSSPLAY', 'ONLINE  ›  MODO DUAL DIMENSION')

    # --- CARTÃO HERO (Destaque principal: Partida Rápida Celular vs PC)
    hx0, hy0, hx1, hy1 = 80, 290, 1620, 680
    tech_panel(pic, (hx0, hy0, hx1, hy1), c=42, accent=PC_BRIGHT, alpha=230,
               fill_grad=[(0, (255, 232, 130, 255)), (0.55, (245, 185, 52, 255)), (1, (205, 128, 22, 255))])
    # Faixa escura interna à direita para o duelo Smartphone x PC
    poly_grad(pic, chamfer_pts(1020, 316, 1590, 654, 28), [(0, (14, 24, 52, 245)), (1, (8, 14, 34, 245))], CY_BRIGHT + (200,), 3)
    icon_phone(pic, 1145, 470, 145, CY_BRIGHT)
    grad_text(pic, (1305, 470), 'VS', 'kanit', 78, [(0, WHITE + (255,)), (1, PC_BRIGHT + (255,))], 'mm', 3, NAVY + (255,))
    icon_pc(pic, 1465, 475, 145, PC_BRIGHT)
    text(pic, (1305, 608), 'EXCLUSIVO ANDROID × PC', 'kanit', 26, CY_BRIGHT + (255,), 'mm')

    # Textos do Hero
    poly_grad(pic, chamfer_pts(118, 326, 460, 376, 12), [(0, NAVY2 + (255,)), (1, NAVY + (255,))], WHITE + (160,), 2)
    text(pic, (289, 352), 'FILA PRINCIPAL · SELECIONADO', 'chak', 22, PC_BRIGHT + (255,), 'mm')
    text(pic, (118, 442), 'PARTIDA RÁPIDA', 'kanit', 76, NAVY + (255,), 'lm')
    text(pic, (118, 512), 'Celular enfrenta apenas PC — nunca mesma plataforma', 'chak', 30, (28, 38, 72, 255), 'lm')
    # Contadores ao vivo dentro do Hero
    poly_grad(pic, chamfer_pts(118, 560, 520, 642, 16), [(0, (14, 24, 52, 225)), (1, (10, 18, 38, 225))], CY_BRIGHT + (210,), 2)
    text(pic, (148, 601), '42 ANDROID', 'kanit', 32, CY_BRIGHT + (255,), 'lm')
    text(pic, (496, 601), '6 na fila', 'chak', 24, SOFT + (255,), 'rm')
    poly_grad(pic, chamfer_pts(544, 560, 960, 642, 16), [(0, (14, 24, 52, 225)), (1, (10, 18, 38, 225))], PC_BRIGHT + (210,), 2)
    text(pic, (574, 601), '58 PC', 'kanit', 32, PC_BRIGHT + (255,), 'lm')
    text(pic, (936, 601), '9 na fila', 'chak', 24, SOFT + (255,), 'rm')

    # --- DOIS CARTÕES INFERIORES (Salas & Lobbies — todas as plataformas livres)
    cards_bot = [
        (80, 718, 830, 1045, 'CRIAR SALA / LOBBY', 'SALA 1×1 OU LOBBY ATÉ 8', 'PC e Android liberados juntos', 'CÓDIGO PREFIXO X', CY_BRIGHT, 'team'),
        (868, 718, 1620, 1045, 'ENTRAR POR CÓDIGO', 'PORTAL CROSSPLAY (X•••••)', 'Conecte em salas de PC ou Android', 'ACESSO + ESPECTADOR', PC_BRIGHT, 'online'),
    ]
    for x0, y0, x1, y1, title, sub1, sub2, badge, acc, ic in cards_bot:
        tech_panel(pic, (x0, y0, x1, y1), c=32, accent=acc, alpha=215)
        disc(pic, x0 + 78, y0 + 82, 46, ic, False)
        text(pic, (x0 + 148, y0 + 66), title, 'kanit', 46, WHITE + (255,), 'lm')
        text(pic, (x0 + 148, y0 + 114), sub1, 'chak', 25, acc + (255,), 'lm')
        text(pic, (x0 + 40, y0 + 195), sub2, 'chak', 30, SOFT + (255,), 'lm')
        poly_grad(pic, chamfer_pts(x0 + 40, y1 - 82, x0 + 380, y1 - 30, 12), [(0, acc[:3] + (45,)), (1, acc[:3] + (18,))], acc + (180,), 2)
        text(pic, (x0 + 210, y1 - 56), badge, 'kanit', 24, acc + (255,), 'mm')

    # Pill de status no canto inferior direito sobre o Trunks
    tech_panel(pic, (1720, 910, 2630, 1045), c=24, accent=CY_BRIGHT, alpha=210)
    text(pic, (1760, 954), 'SERVIDOR ISOLADO DOS OUTROS MODOS', 'kanit', 28, PC_BRIGHT + (255,), 'lm')
    text(pic, (1760, 1002), 'bt4-crossplay.mellamannau22.workers.dev  ·  Ping 24 ms', 'chak', 25, SOFT + (255,), 'lm')

    bottom_bar(pic, [('x', 'Selecionar'), ('t', 'Voltar ao Online')])
    pic.save('02-crossplay-hub.png')


# ---------------------------------------------------------------- 3. Partida Rápida (Split Diagonal Celular × PC!)
def s3_crossplay_rapida():
    pic = crossplay_bg(split=True)
    crossplay_header(pic, 'ARENA CELULAR VS PC', 'ONLINE  ›  CROSSPLAY  ›  PARTIDA RÁPIDA',
                     right_tag='TRAVA ATIVA · NUNCA PAREIA MESMA PLATAFORMA')

    # --- LADO ESQUERDO: SEU LADO (ANDROID / CIANO)
    tech_panel(pic, (80, 300, 1020, 860), c=42, accent=CY_BRIGHT, alpha=215)
    plat_pill(pic, 126, 365, 'ANDROID', 28)
    text(pic, (974, 365), 'SEU LADO', 'kanit', 30, CY_BRIGHT + (255,), 'rm')
    icon_phone(pic, 300, 585, 220, CY_BRIGHT)
    text(pic, (470, 505), 'Regulus', 'kanit', 66, WHITE + (255,), 'lm')
    text(pic, (470, 570), 'América do Sul · Brasil', 'chak', 30, SOFT + (255,), 'lm')
    text(pic, (470, 622), 'Rollback: Automático', 'chak', 28, CY_BRIGHT + (240,), 'lm')
    ping_bars(pic, 470, 668, 24, CY_BRIGHT)
    text(pic, (530, 678), '24 ms', 'kanit', 30, WHITE + (255,), 'lm')
    # Barra inferior do cartão esquerdo
    poly_grad(pic, chamfer_pts(126, 754, 974, 822, 16), [(0, CY_DARK + (220,)), (1, (8, 36, 44, 220))], CY_BRIGHT + (160,), 2)
    text(pic, (550, 788), '6 jogadores Android aguardando rival de PC', 'chak', 26, WHITE + (245,), 'mm')

    # --- LADO DIREITO: RIVAL (PC / DOURADO)
    tech_panel(pic, (1690, 300, 2630, 860), c=42, accent=PC_BRIGHT, alpha=215)
    plat_pill(pic, 1736, 365, 'PC', 28)
    text(pic, (2584, 365), 'RIVAL EXCLUSIVO', 'kanit', 30, PC_BRIGHT + (255,), 'rm')
    icon_pc(pic, 2400, 585, 220, PC_BRIGHT)
    text(pic, (1736, 505), 'OPONENTE PC', 'kanit', 62, PC_BRIGHT + (255,), 'lm')
    text(pic, (1736, 570), 'Pareamento direto via', 'chak', 30, SOFT + (255,), 'lm')
    text(pic, (1736, 614), 'servidor dedicado do PC', 'chak', 30, WHITE + (255,), 'lm')
    text(pic, (1736, 678), '9 PCs prontos na fila', 'kanit', 32, (120, 250, 180, 255), 'lm')
    poly_grad(pic, chamfer_pts(1736, 754, 2584, 822, 16), [(0, PC_DARK + (220,)), (1, (56, 30, 10, 220))], PC_BRIGHT + (160,), 2)
    text(pic, (2160, 788), 'Nunca cai contra outro Android nesta fila', 'chak', 26, WHITE + (245,), 'mm')

    # --- CENTRO: NÚCLEO VS + SELETOR DE FORMATO (1x1 ou EQUIPES)
    cx = W // 2
    grad_text(pic, (cx, 395), 'VS', 'kanit', 132, [(0, WHITE + (255,)), (0.5, PC_BRIGHT + (255,)), (1, CY_BRIGHT + (255,))], 'mm', 5, NAVY + (255,), 8)

    # Abas centrais de formato
    formats = [('1 CONTRA 1', 'Duelo solo', True), ('EQUIPES', 'Até 5 × 5', False)]
    for i, (ft, fs, lit) in enumerate(formats):
        fy = 515 + i * 165
        box = (cx - 270, fy, cx + 270, fy + 136)
        if lit:
            tech_panel(pic, box, c=26, accent=PC_BRIGHT, alpha=245,
                       fill_grad=[(0, (255, 236, 145, 255)), (1, PC_MID + (255,))])
            text(pic, (cx, fy + 50), ft, 'kanit', 48, NAVY + (255,), 'mm')
            text(pic, (cx, fy + 100), fs, 'chak', 26, NAVY2 + (255,), 'mm')
        else:
            tech_panel(pic, box, c=26, accent=CY_BRIGHT, alpha=210)
            text(pic, (cx, fy + 50), ft, 'kanit', 44, WHITE + (255,), 'mm')
            text(pic, (cx, fy + 100), fs, 'chak', 26, SOFT + (255,), 'mm')

    # --- BOTÃO GIGANTE INFERIOR DE BUSCA
    tech_panel(pic, (560, 910, 2152, 1038), c=30, accent=CY_BRIGHT, alpha=235,
               fill_grad=[(0, (16, 175, 160, 245)), (0.5, (28, 72, 130, 245)), (1, (220, 145, 30, 245))])
    text(pic, (cx, 974), '▶   INICIAR BUSCA CELULAR × PC   (1 CONTRA 1)', 'kanit', 44, WHITE + (255,), 'mm', shadow_px=3)

    bottom_bar(pic, [('x', 'Iniciar busca'), ('lr', 'Alternar 1×1 / Equipes'), ('t', 'Voltar')])
    pic.save('03-crossplay-rapida.png')


# ---------------------------------------------------------------- 4. Buscando Rival (Ponte Orbital de Dados!)
def s4_crossplay_buscando():
    pic = crossplay_bg(split=False)
    crossplay_header(pic, 'SINCRONIZANDO CONFRONTO', 'ONLINE  ›  CROSSPLAY  ›  FILA ATIVA (1 CONTRA 1)',
                     right_tag='FILTRO EXCLUSIVO: ANDROID → PC')

    cy = 585
    # Ponte de dados holográfica ligando Smartphone (esq) -> Núcleo Orbital (centro) -> Monitor PC (dir)
    l = pic.layer(); d = pic.d(l)
    # Feixe esquerdo (Ciano)
    for dy, alpha in [(-14, 70), (0, 220), (14, 70)]:
        d.line(P(590, cy + dy, 1130, cy + dy), fill=CY_BRIGHT + (alpha,), width=5 * S)
    # Feixe direito (Dourado)
    for dy, alpha in [(-14, 70), (0, 220), (14, 70)]:
        d.line(P(1582, cy + dy, 2120, cy + dy), fill=PC_BRIGHT + (alpha,), width=5 * S)
    # Pulsos viajando na ponte
    for px in [720, 860, 1000]:
        d.ellipse(P(px - 10, cy - 10, px + 10, cy + 10), fill=CY_BRIGHT + (255,))
    for px in [1710, 1850, 1990]:
        d.ellipse(P(px - 10, cy - 10, px + 10, cy + 10), fill=PC_BRIGHT + (255,))
    # Anéis orbitais centrais
    cx = W // 2
    for r, col, w in [(245, CY_BRIGHT + (70,), 3), (195, PC_BRIGHT + (120,), 4), (148, WHITE + (180,), 3)]:
        d.ellipse(P(cx - r, cy - r, cx + r, cy + r), outline=col, width=w * S)
    d.arc(P(cx - 245, cy - 245, cx + 245, cy + 245), -70, 50, fill=CY_BRIGHT + (255,), width=8 * S)
    d.arc(P(cx - 195, cy - 195, cx + 195, cy + 195), 110, 230, fill=PC_BRIGHT + (255,), width=8 * S)
    pic.put(l)

    # Nó esquerdo: VOCÊ (ANDROID)
    tech_panel(pic, (110, 355, 620, 815), c=36, accent=CY_BRIGHT, alpha=225)
    plat_pill(pic, 152, 412, 'ANDROID', 24)
    text(pic, (578, 412), 'VOCÊ', 'kanit', 26, CY_BRIGHT + (255,), 'rm')
    icon_phone(pic, 365, 560, 175, CY_BRIGHT)
    text(pic, (365, 705), 'Regulus', 'kanit', 52, WHITE + (255,), 'mm')
    text(pic, (365, 760), 'Brasil · 24 ms · Pronto', 'chak', 26, SOFT + (255,), 'mm')

    # Núcleo central: Tempo + VS
    grad_text(pic, (cx, cy - 32), '0:08', 'kanit', 98, [(0, WHITE + (255,)), (1, PC_BRIGHT + (255,))], 'mm', 4, NAVY + (255,))
    text(pic, (cx, cy + 56), 'PROCURANDO PC', 'kanit', 32, CY_BRIGHT + (255,), 'mm')
    text(pic, (cx, cy + 98), '9 PCs na fila', 'chak', 26, SOFT + (255,), 'mm')

    # Nó direito: ALVO (PC)
    tech_panel(pic, (2092, 355, 2602, 815), c=36, accent=PC_BRIGHT, alpha=215)
    plat_pill(pic, 2134, 412, 'PC', 24)
    text(pic, (2560, 412), 'ALVO', 'kanit', 26, PC_BRIGHT + (255,), 'rm')
    icon_pc(pic, 2347, 560, 175, PC_BRIGHT)
    text(pic, (2347, 705), 'AGUARDANDO...', 'kanit', 44, PC_BRIGHT + (255,), 'mm')
    text(pic, (2347, 760), 'Somente jogadores PC', 'chak', 26, SOFT + (255,), 'mm')

    # Linha do tempo de etapas da conexão (inédita!)
    tech_panel(pic, (110, 880, 2602, 1030), c=28, accent=CY_BRIGHT, alpha=210)
    steps = [
        ('1. SERVIDOR PC CONECTADO', 'bt4-crossplay ativo', True, CY_BRIGHT),
        ('2. FILTRO ANTI-MESMA-PLATAFORMA', 'Ignorando outros Android', True, CY_BRIGHT),
        ('3. PAREANDO RIVAL DE PC', 'Verificando menor ping...', False, PC_BRIGHT),
    ]
    for i, (st, sd, done, col) in enumerate(steps):
        sx = 175 + i * 815
        l = pic.layer(); d = pic.d(l)
        d.ellipse(P(sx, 935, sx + 38, 973), fill=(col + (255,) if done else (20, 30, 58, 255)), outline=col + (255,), width=4 * S)
        pic.put(l)
        if done:
            text(pic, (sx + 19, 954), 'OK', 'kanit', 18, NAVY + (255,), 'mm')
        text(pic, (sx + 56, 938), st, 'kanit', 28, (WHITE if done else col) + (255,), 'lm')
        text(pic, (sx + 56, 978), sd, 'chak', 24, SOFT + (255,), 'lm')

    bottom_bar(pic, [('t', 'Cancelar busca')])
    pic.save('04-crossplay-buscando.png')


# ---------------------------------------------------------------- 5. Criar Sala / Lobby (Forja + Passe Holográfico X!)
def s5_crossplay_criar():
    pic = crossplay_bg(split=False)
    crossplay_header(pic, 'FORJA DE SALA / LOBBY', 'ONLINE  ›  CROSSPLAY  ›  CRIAR SESSÃO',
                     right_tag='TODAS AS PLATAFORMAS LIBERADAS AQUI')

    # Topo esquerdo: Seletor visual de 2 modos (Sala 1x1 vs Lobby até 8)
    modes_box = [
        (80, 290, 770, 455, 'SALA PRIVADA', 'Duelo direto 1×1 ou equipes', False, CY_BRIGHT),
        (805, 290, 1545, 455, 'LOBBY CROSSPLAY', 'Até 8 jogadores + espectadores', True, PC_BRIGHT),
    ]
    for x0, y0, x1, y1, t, s, lit, acc in modes_box:
        if lit:
            tech_panel(pic, (x0, y0, x1, y1), c=28, accent=PC_BRIGHT, alpha=245,
                       fill_grad=[(0, (255, 236, 145, 255)), (1, PC_MID + (255,))])
            text(pic, (x0 + 42, y0 + 58), t, 'kanit', 46, NAVY + (255,), 'lm')
            text(pic, (x0 + 42, y0 + 114), s, 'chak', 28, NAVY2 + (255,), 'lm')
            poly_grad(pic, chamfer_pts(x1 - 148, y0 + 56, x1 - 32, y0 + 108, 12), [(0, NAVY2 + (255,)), (1, NAVY + (255,))], WHITE + (180,), 2)
            text(pic, (x1 - 90, y0 + 82), 'ATIVO', 'kanit', 24, PC_BRIGHT + (255,), 'mm')
        else:
            tech_panel(pic, (x0, y0, x1, y1), c=28, accent=CY_BRIGHT, alpha=205)
            text(pic, (x0 + 42, y0 + 58), t, 'kanit', 42, WHITE + (255,), 'lm')
            text(pic, (x0 + 42, y0 + 114), s, 'chak', 28, SOFT + (255,), 'lm')

    # Grade 2×3 de regras em módulos compactos (substituindo a lista vertical reciclada!)
    rules_grid = [
        ('MODO DE BATALHA', 'Equipes', CY_BRIGHT),
        ('LUTADORES / TIME', '3 por equipe', CY_BRIGHT),
        ('LIMITE DE DP', '15 DP', PC_BRIGHT),
        ('TEMPO DE LUTA', '180 segundos', CY_BRIGHT),
        ('ROLLBACK', 'Automático', CY_BRIGHT),
        ('ESPECTADORES', 'Liberado (Sim)', CY_BRIGHT),
    ]
    for idx, (lbl, val, acc) in enumerate(rules_grid):
        col_i, row_i = idx % 2, idx // 2
        x0 = 80 + col_i * 745
        y0 = 492 + row_i * 184
        tech_panel(pic, (x0, y0, x0 + 720, y0 + 156), c=24, accent=acc, alpha=210)
        text(pic, (x0 + 36, y0 + 44), lbl, 'chak', 24, SOFT + (255,), 'lm', spacing=2)
        text(pic, (x0 + 36, y0 + 104), val, 'kanit', 44, WHITE + (255,), 'lm')
        text(pic, (x0 + 682, y0 + 104), '◀  ▶', 'chak', 32, acc + (255,), 'rm')

    # Direita: CARTÃO-PASSE HOLOGRÁFICO CROSSPLAY ("PASS X7K2MP")
    px0, py0, px1, py1 = 1610, 290, 2630, 1020
    tech_panel(pic, (px0, py0, px1, py1), c=44, accent=PC_BRIGHT, alpha=230)
    # Faixa superior do passe
    poly_grad(pic, chamfer_pts(px0 + 34, py0 + 34, px1 - 34, py0 + 124, 18),
              [(0, CY_DARK + (240,)), (0.5, NAVY2 + (240,)), (1, PC_DARK + (240,))], WHITE + (120,), 2)
    text(pic, (px0 + 66, py0 + 79), 'PASSE DE ACESSO CROSSPLAY', 'kanit', 34, WHITE + (255,), 'lm')
    plat_pill(pic, px1 - 290, py0 + 79, 'PC', 20)
    plat_pill(pic, px1 - 190, py0 + 79, 'ANDROID', 20)

    # Código X gigante em 6 módulos chanfrados
    text(pic, (px0 + 510, py0 + 185), 'CÓDIGO DO LOBBY (PREFIXO X)', 'chak', 28, SOFT + (255,), 'mm', spacing=2)
    for k, ch in enumerate('X7K2MP'):
        bx = px0 + 48 + k * 156
        is_x = (k == 0)
        fg = [(0, PC_BRIGHT + (255,)), (1, PC_MID + (255,))] if is_x else [(0, (245, 250, 255, 245)), (1, (205, 218, 240, 245))]
        poly_grad(pic, chamfer_pts(bx, py0 + 225, bx + 138, py0 + 375, 18), fg, (CY_BRIGHT if not is_x else WHITE) + (235,), 3)
        text(pic, (bx + 69, py0 + 300), ch, 'kanit', 84, NAVY + (255,), 'mm')

    # Botão copiar centralizado
    poly_grad(pic, chamfer_pts(px0 + 270, py0 + 415, px0 + 750, py0 + 485, 16), [(0, CY_BRIGHT + (255,)), (1, CY_MID + (255,))], WHITE + (220,), 2)
    text(pic, (px0 + 510, py0 + 450), 'COPIAR CÓDIGO  X7K2MP', 'kanit', 32, NAVY + (255,), 'mm')

    # Caixa de liberdade de plataformas
    poly_grad(pic, chamfer_pts(px0 + 44, py0 + 530, px1 - 44, py1 - 42, 22),
              [(0, (12, 34, 48, 225)), (1, (10, 22, 42, 225))], CY_BRIGHT + (180,), 2)
    text(pic, (px0 + 510, py0 + 576), 'PLATAFORMAS LIBERADAS EM SALAS E LOBBIES', 'kanit', 28, CY_BRIGHT + (255,), 'mm')
    text(pic, (px0 + 510, py0 + 626), 'PC × PC   ·   Android × Android   ·   Celular × PC', 'kanit', 28, WHITE + (255,), 'mm')
    text(pic, (px0 + 510, py0 + 670), 'Qualquer amigo entra com este código pelo servidor CrossPlay.', 'chak', 24, SOFT + (255,), 'mm')

    bottom_bar(pic, [('lr', 'Ajustar regra'), ('st', 'Abrir Lobby CrossPlay'), ('t', 'Voltar')])
    pic.save('05-crossplay-criar-sala.png')


# ---------------------------------------------------------------- 6. Entrar no CrossPlay (Terminal Portal X!)
def s6_crossplay_entrar():
    pic = crossplay_bg(split=False)
    crossplay_header(pic, 'PORTAL DE CÓDIGO X', 'ONLINE  ›  CROSSPLAY  ›  ENTRAR EM SALA / LOBBY',
                     right_tag='CONEXÃO DIRETA · SERVIDOR PC')

    # Barra superior centralizada de entrada do código X
    cx = W // 2
    tech_panel(pic, (260, 285, 2452, 510), c=36, accent=CY_BRIGHT, alpha=225)
    text(pic, (315, 336), 'DIGITE O CÓDIGO DE 6 CARACTERES (INICIADO POR X)', 'chak', 28, CY_BRIGHT + (255,), 'lm', spacing=2)
    for k, ch in enumerate('X7K2  '):
        bx = 315 + k * 215
        on = ch.strip() != ''
        is_x = (k == 0)
        is_cur = (k == 4)
        if is_x:
            fg = [(0, PC_BRIGHT + (255,)), (1, PC_MID + (255,))]
            brd = WHITE + (255,)
        elif on:
            fg = [(0, (240, 248, 255, 240)), (1, (200, 215, 240, 240))]
            brd = CY_BRIGHT + (230,)
        else:
            fg = [(0, (28, 42, 78, 175)), (1, (14, 22, 46, 175))]
            brd = (PC_BRIGHT if is_cur else (160, 195, 240)) + (255 if is_cur else 100,)
        poly_grad(pic, chamfer_pts(bx, 370, bx + 185, 482, 18), fg, brd, 4 if is_cur else 2)
        if on:
            text(pic, (bx + 92, 426), ch, 'kanit', 76, NAVY + (255,), 'mm')
        elif is_cur:
            text(pic, (bx + 92, 426), '_', 'kanit', 72, PC_BRIGHT + (255,), 'mm')

    # Botões rápidos ao lado do código (COLAR + ESPECTADOR)
    poly_grad(pic, chamfer_pts(1635, 370, 1980, 482, 18), [(0, PC_BRIGHT + (255,)), (1, PC_MID + (255,))], WHITE + (220,), 2)
    text(pic, (1807, 426), 'COLAR', 'kanit', 38, NAVY + (255,), 'mm')
    poly_grad(pic, chamfer_pts(2015, 370, 2400, 482, 18), [(0, (26, 44, 82, 235)), (1, (14, 24, 52, 235))], CY_BRIGHT + (220,), 2)
    text(pic, (2207, 426), 'ASSISTIR', 'kanit', 36, CY_BRIGHT + (255,), 'mm')

    # Teclado futurista chanfrado centralizado
    keys = ['ABCDEFGHI', 'JKLMNOPQR', 'STUVWXYZ0', '123456789']
    kx0 = 260
    for r, line in enumerate(keys):
        for c, ch in enumerate(line):
            x = kx0 + c * 246
            y = 548 + r * 120
            lit = (r, c) == (1, 3)  # M
            box = (x, y, x + 224, y + 102)
            if lit:
                poly_grad(pic, chamfer_pts(*box, 16), [(0, PC_BRIGHT + (255,)), (1, PC_MID + (255,))], WHITE + (255,), 3)
                text(pic, (x + 112, y + 51), ch, 'kanit', 54, NAVY + (255,), 'mm')
            else:
                poly_grad(pic, chamfer_pts(*box, 16), [(0, (26, 40, 76, 210)), (1, (14, 22, 46, 225))], (175, 215, 255, 110), 2)
                text(pic, (x + 112, y + 51), ch, 'kanit', 50, WHITE + (255,), 'mm')

    bottom_bar(pic, [('x', 'Digitar'), ('s', 'Apagar'), ('st', 'Entrar no Portal'), ('t', 'Voltar')])
    pic.save('06-crossplay-entrar.png')


# ---------------------------------------------------------------- 7. Lobby CrossPlay (Arena Equipe 1 VS Equipe 2!)
def s7_crossplay_lobby():
    pic = crossplay_bg(split=False)
    crossplay_header(pic, 'LOBBY X7K2MP', 'ONLINE  ›  CROSSPLAY  ›  ARENA EQUIPES 3×3',
                     right_tag='2 PC  ·  2 ANDROID  ·  2 ASSISTINDO')

    # --- COLUNA EQUIPE 1 (Esquerda)
    tech_panel(pic, (80, 290, 880, 910), c=34, accent=CY_BRIGHT, alpha=215)
    poly_grad(pic, chamfer_pts(108, 316, 852, 384, 16), [(0, (24, 115, 195, 235)), (1, (14, 64, 125, 235))], CY_BRIGHT + (220,), 2)
    text(pic, (140, 350), 'EQUIPE 1', 'kanit', 38, WHITE + (255,), 'lm')
    text(pic, (820, 350), '2 / 3 VAGAS', 'chak', 26, CY_BRIGHT + (255,), 'rm')

    team1 = [
        ('Regulus', 'ANDROID', 0, 'ANFITRIÃO', True),
        ('KakarotoPC', 'PC', 34, '34 ms', True),
        (None, None, 0, 'VAGA LIVRE (PC OU ANDROID)', False),
    ]
    for k, (name, plat, ms, ping_txt, ready) in enumerate(team1):
        y = 412 + k * 158
        box = (108, y, 852, y + 138)
        if name:
            acc = PC_BRIGHT if plat == 'PC' else CY_BRIGHT
            tech_panel(pic, box, c=20, accent=acc, alpha=215)
            if plat == 'PC':
                icon_pc(pic, 164, y + 69, 64, PC_BRIGHT)
            else:
                icon_phone(pic, 164, y + 69, 68, CY_BRIGHT)
            text(pic, (226, y + 48), name, 'kanit', 40, WHITE + (255,), 'lm')
            plat_pill(pic, 226, y + 98, plat, 19)
            if ms > 0:
                ping_bars(pic, 405, y + 88, ms, (90, 245, 165))
                text(pic, (462, y + 98), ping_txt, 'chak', 25, SOFT + (255,), 'lm')
            else:
                text(pic, (405, y + 98), ping_txt, 'kanit', 24, PC_BRIGHT + (255,), 'lm')
            poly_grad(pic, chamfer_pts(650, y + 42, 828, y + 96, 12),
                      [(0, (90, 245, 165, 245)), (1, (35, 175, 115, 245))], WHITE + (180,), 2)
            text(pic, (739, y + 69), 'PRONTO', 'kanit', 26, NAVY + (255,), 'mm')
        else:
            poly_grad(pic, chamfer_pts(*box, 20), [(0, (255, 255, 255, 18)), (1, (255, 255, 255, 8))], (180, 210, 255, 70), 2)
            text(pic, (480, y + 69), ping_txt, 'chak', 28, SOFT + (175,), 'mm')

    # --- COLUNA EQUIPE 2 (Centro)
    tech_panel(pic, (945, 290, 1745, 910), c=34, accent=PC_BRIGHT, alpha=215)
    poly_grad(pic, chamfer_pts(973, 316, 1717, 384, 16), [(0, (195, 58, 52, 235)), (1, (120, 28, 30, 235))], PC_BRIGHT + (220,), 2)
    text(pic, (1005, 350), 'EQUIPE 2', 'kanit', 38, WHITE + (255,), 'lm')
    text(pic, (1685, 350), '2 / 3 VAGAS', 'chak', 26, PC_BRIGHT + (255,), 'rm')

    team2 = [
        ('YAMI', 'PC', 49, '49 ms', True),
        ('Geovany', 'ANDROID', 62, '62 ms', False),
        (None, None, 0, 'VAGA LIVRE (PC OU ANDROID)', False),
    ]
    for k, (name, plat, ms, ping_txt, ready) in enumerate(team2):
        y = 412 + k * 158
        box = (973, y, 1717, y + 138)
        if name:
            acc = PC_BRIGHT if plat == 'PC' else CY_BRIGHT
            tech_panel(pic, box, c=20, accent=acc, alpha=215)
            if plat == 'PC':
                icon_pc(pic, 1029, y + 69, 64, PC_BRIGHT)
            else:
                icon_phone(pic, 1029, y + 69, 68, CY_BRIGHT)
            text(pic, (1091, y + 48), name, 'kanit', 40, WHITE + (255,), 'lm')
            plat_pill(pic, 1091, y + 98, plat, 19)
            ping_bars(pic, 1270, y + 88, ms, (90, 245, 165) if ms < 60 else PC_BRIGHT)
            text(pic, (1327, y + 98), ping_txt, 'chak', 25, SOFT + (255,), 'lm')
            if ready:
                poly_grad(pic, chamfer_pts(1515, y + 42, 1693, y + 96, 12),
                          [(0, (90, 245, 165, 245)), (1, (35, 175, 115, 245))], WHITE + (180,), 2)
                text(pic, (1604, y + 69), 'PRONTO', 'kanit', 26, NAVY + (255,), 'mm')
            else:
                poly_grad(pic, chamfer_pts(1475, y + 42, 1693, y + 96, 12),
                          [(0, (42, 56, 94, 235)), (1, (24, 34, 62, 235))], PC_BRIGHT + (190,), 2)
                text(pic, (1584, y + 69), 'ESCOLHENDO', 'kanit', 23, PC_BRIGHT + (255,), 'mm')
        else:
            poly_grad(pic, chamfer_pts(*box, 20), [(0, (255, 255, 255, 18)), (1, (255, 255, 255, 8))], (180, 210, 255, 70), 2)
            text(pic, (1345, y + 69), ping_txt, 'chak', 28, SOFT + (175,), 'mm')

    # Selo VS entre Equipe 1 e Equipe 2
    grad_text(pic, (912, 600), 'VS', 'kanit', 64, [(0, WHITE + (255,)), (1, PC_BRIGHT + (255,))], 'mm', 4, NAVY + (255,))

    # Barra de espectadores embaixo das equipes
    tech_panel(pic, (80, 938, 1745, 1032), c=20, accent=CY_BRIGHT, alpha=205)
    text(pic, (120, 985), 'ESPECTADORES (2):', 'kanit', 28, CY_BRIGHT + (255,), 'lm')
    text(pic, (420, 985), 'EndyGer [PC]   ·   Nauta [ANDROID]', 'chak', 28, WHITE + (255,), 'lm')
    text(pic, (1705, 985), '3 de 4 prontos', 'kanit', 28, PC_BRIGHT + (255,), 'rm')

    # --- COLUNA DIREITA: CHAT CROSSPLAY
    tech_panel(pic, (1795, 290, 2630, 1032), c=34, accent=PC_BRIGHT, alpha=215)
    text(pic, (1835, 346), 'CHAT CROSSPLAY', 'kanit', 40, PC_BRIGHT + (255,), 'lm')
    msgs = [
        ('KakarotoPC', 'PC', 'finalmente celular vs pc!'),
        ('Regulus', 'ANDROID', 'bora 2x2 aqui no lobby'),
        ('YAMI', 'PC', 'ping liso 49ms no server'),
        ('Geovany', 'ANDROID', 'já escolhi meu time'),
        ('EndyGer', 'PC', 'assistindo de camarote'),
    ]
    for k, (n, pl, m) in enumerate(msgs):
        y = 402 + k * 102
        poly_grad(pic, chamfer_pts(1828, y, 2596, y + 86, 14), [(0, (255, 255, 255, 26)), (1, (255, 255, 255, 10))],
                  (PC_BRIGHT if pl == 'PC' else CY_BRIGHT) + (110,), 2)
        c_name = PC_BRIGHT if pl == 'PC' else CY_BRIGHT
        tag = '[PC]' if pl == 'PC' else '[CEL]'
        text(pic, (1852, y + 28), f'{tag} {n}', 'kanit', 24, c_name + (255,), 'lm')
        text(pic, (1852, y + 60), m, 'chak', 27, WHITE + (255,), 'lm')

    poly_grad(pic, chamfer_pts(1828, 932, 2596, 1004, 14), [(0, (255, 255, 255, 45)), (1, (255, 255, 255, 20))], CY_BRIGHT + (180,), 2)
    text(pic, (1856, 968), 'Enviar mensagem para o lobby…', 'chak', 26, (255, 255, 255, 165), 'lm')

    bottom_bar(pic, [('st', 'Pronto'), ('x', 'Escolher lutadores'), ('s', 'Chat'), ('t', 'Sair')])
    pic.save('07-crossplay-lobby.png')


# ---------------------------------------------------------------- Folha resumo
def make_sheet():
    files = [
        '01-principal-com-crossplay.png',
        '02-crossplay-hub.png',
        '03-crossplay-rapida.png',
        '04-crossplay-buscando.png',
        '05-crossplay-criar-sala.png',
        '06-crossplay-entrar.png',
        '07-crossplay-lobby.png',
    ]
    tw_tile, th_tile = 960, 432
    pad = 28
    cols, rows = 2, 4
    sheet = Image.new('RGB', (cols * tw_tile + (cols + 1) * pad, rows * (th_tile + 42) + pad + 70), (8, 13, 30))
    draw = ImageDraw.Draw(sheet)
    for idx, fname in enumerate(files):
        im = Image.open(os.path.join(HERE, fname)).convert('RGB').resize((tw_tile, th_tile), Image.LANCZOS)
        r, c = idx // cols, idx % cols
        x = pad + c * (tw_tile + pad)
        y = 70 + r * (th_tile + 42)
        sheet.paste(im, (x, y))
        draw.rectangle([x, y, x + tw_tile, y + th_tile], outline=(70, 245, 220), width=2)
    sheet.save(os.path.join(HERE, 'folha-crossplay-bt4.jpg'), quality=92)
    print('ok folha-crossplay-bt4.jpg')


if __name__ == '__main__':
    only_inner = '--inner' in sys.argv
    if not only_inner:
        s1_principal_crossplay()
    s2_crossplay_hub()
    s3_crossplay_rapida()
    s4_crossplay_buscando()
    s5_crossplay_criar()
    s6_crossplay_entrar()
    s7_crossplay_lobby()
    make_sheet()
    if not only_inner and '--no-anim' not in sys.argv:
        s1_principal_animada()
    print('ALL UNIQUE CROSSPLAY SCREENS GENERATED')
