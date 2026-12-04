"""Chromecast test media (see Sky/doc/chromecast.md), with PyAV, numpy, qrcode and Pillow.

  python media.py [folder]    the media folder next to this script by default
"""

import av, fractions, numpy, os, pathlib, qrcode, sys
from PIL import Image, ImageDraw


def video(name, codec, width, height, rate, frames, draw, options={}, bitRate=0,
          format='yuv420p', container=None):
    out = av.open(name, 'w', format=container)
    stream = out.add_stream(codec, rate=rate, options=options)
    stream.width, stream.height, stream.pix_fmt = width, height, format
    if bitRate: stream.bit_rate = bitRate
    for i in range(frames):
        frame = draw(i)
        if isinstance(frame, Image.Image): frame = av.VideoFrame.from_image(frame)
        else: frame = av.VideoFrame.from_ndarray(frame, format='rgb24')
        frame = frame.reformat(format=format)
        frame.pts, frame.time_base = i, fractions.Fraction(1, rate)
        for packet in stream.encode(frame): out.mux(packet)
    for packet in stream.encode(): out.mux(packet)
    out.close()


def gradient(width, height, step, channel=0):
    def draw(i):
        image = numpy.zeros((height, width, 3), numpy.uint8)
        image[:, :, channel] = (numpy.arange(width) + i * step) % 256
        image[:, :, 2] = i % 256
        return image
    return draw


def tone(stream, out, seconds, frequency, rate, layout, size):
    channels = av.AudioLayout(layout).nb_channels
    for t in range(0, seconds * rate, size):
        x = numpy.arange(t, t + size) / rate
        data = (0.3 * numpy.sin(2 * numpy.pi * frequency * x)).astype('float32')
        frame = av.AudioFrame.from_ndarray(numpy.tile(data, (channels, 1)), format='fltp',
                                           layout=layout)
        frame.sample_rate, frame.pts = rate, t
        for packet in stream.encode(frame): out.mux(packet)
    for packet in stream.encode(): out.mux(packet)


def main():
    if len(sys.argv) > 1: d = sys.argv[1]
    else:                 d = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'media')
    os.makedirs(d + '/hls', exist_ok=True)

    # NOTE: MPEG-2 1080p25, transcoded on every device. H264 High 1080p25, copied.
    video(d + '/test-mpeg2.mkv', 'mpeg2video', 1920, 1080, 25, 25 * 60, gradient(1920, 1080, 8),
          bitRate=12000000)
    video(d + '/test-h264.mp4', 'libx264', 1920, 1080, 25, 25 * 60, gradient(1920, 1080, 8),
          {'preset': 'veryfast', 'crf': '20', 'profile': 'high'})

    # NOTE: A QR code per second for getFrame, 40 s.
    codes = {}
    def code(i):
        second = i // 25
        if second not in codes:
            codes[second] = qrcode.make('SKY-%02d' % second).convert('RGB').resize(
                                (600, 600), Image.NEAREST)
        image = Image.new('RGB', (1920, 1080), (40 + (i * 3) % 120, 60, 90))
        image.paste(codes[second], (660, 240))
        ImageDraw.Draw(image).text((40, 40), 'SKY-%02d frame %d' % (second, i), fill='white')
        return image
    video(d + '/qr-mpeg2.mkv', 'mpeg2video', 1920, 1080, 25, 25 * 40, code, bitRate=8000000)
    video(d + '/qr-h264.mp4', 'libx264', 1920, 1080, 25, 25 * 40, code,
          {'preset': 'veryfast', 'crf': '20', 'profile': 'high'})

    # NOTE: HEVC 10-bit 5 s, 50 fps MPEG-2 10 s, AV1 from SVT-AV1 30 s.
    video(d + '/test-hevc10.mkv', 'libx265', 1920, 1080, 30, 150, gradient(1920, 1080, 7),
          format='yuv420p10le')
    video(d + '/test-50.mkv', 'mpeg2video', 1280, 720, 50, 500, gradient(1280, 720, 6, 1),
          bitRate=8000000)
    video(d + '/test-av1.mkv', 'libsvtav1', 1920, 1080, 30, 900, gradient(1920, 1080, 8),
          {'preset': '10'})

    # NOTE: FFV1 4:4:4 10 s, decoded in software: its frames go to the encoder in memory.
    video(d + '/test-444.mkv', 'ffv1', 1280, 720, 25, 250, gradient(1280, 720, 6),
          format='yuv444p')

    # NOTE: H264 1440p60, beyond what Room TV decodes (the fallback), and H264 High 4:4:4 1080p25,
    #       never copied and decoded in software (the upload path), 60 s each.
    video(d + '/test-1440p60.mp4', 'libx264', 2560, 1440, 60, 3600, gradient(2560, 1440, 8),
          {'preset': 'veryfast', 'crf': '20', 'profile': 'high'})
    video(d + '/test-h264-444.mp4', 'libx264', 1920, 1080, 25, 1500, gradient(1920, 1080, 8),
          {'preset': 'veryfast', 'crf': '20', 'profile': 'high444'}, format='yuv444p')

    # NOTE: H264 and ADTS AAC in MPEG-TS, as HLS and YouTube live.
    out = av.open(d + '/test-adts.ts', 'w', format='mpegts')
    stream = out.add_stream('libx264', rate=25)
    stream.width, stream.height, stream.pix_fmt = 1280, 720, 'yuv420p'
    audio = out.add_stream('aac', rate=48000, layout='stereo')
    draw = gradient(1280, 720, 5)
    for i in range(250):
        for packet in stream.encode(av.VideoFrame.from_ndarray(draw(i), format='rgb24')):
            out.mux(packet)
        x = numpy.arange(i * 1920, (i + 1) * 1920) / 48000
        data = (0.3 * numpy.sin(2 * numpy.pi * 440 * x)).astype('float32')
        frame = av.AudioFrame.from_ndarray(numpy.stack([data, data]), format='fltp',
                                           layout='stereo')
        frame.sample_rate, frame.pts = 48000, i * 1920
        for packet in audio.encode(frame): out.mux(packet)
    for packet in list(stream.encode()) + list(audio.encode()): out.mux(packet)
    out.close()

    # NOTE: An MP3 with a cover, not a video.
    out = av.open(d + '/test-cover.mp3', 'w')
    audio = out.add_stream('libmp3lame', rate=44100, layout='stereo')
    cover = out.add_stream('mjpeg')
    cover.width, cover.height, cover.pix_fmt = 320, 320, 'yuvj420p'
    cover.disposition = av.stream.Disposition.attached_pic
    image = av.VideoFrame.from_ndarray(numpy.full((320, 320, 3), 200, numpy.uint8),
                                       format='rgb24')
    for packet in list(cover.encode(image)) + list(cover.encode()): out.mux(packet)
    tone(audio, out, 30, 440, 44100, 'stereo', 1152)
    out.close()

    # NOTE: ADTS AAC that goes from 5.1 to stereo at 20 s, as a live stream.
    with open(d + '/test-switch.aac', 'wb') as file:
        for layout, seconds, frequency in (('5.1', 20, 440), ('stereo', 30, 880)):
            name = d + '/part.aac'
            out = av.open(name, 'w', format='adts')
            tone(out.add_stream('aac', rate=48000, layout=layout), out, seconds, frequency,
                 48000, layout, 1024)
            out.close()
            file.write(open(name, 'rb').read())
            os.remove(name)

    # NOTE: An HLS master of two H264 variants, 60 s each.
    master = '#EXTM3U\n'
    for name, width, height, bandwidth in (('v360', 640, 360, 800000),
                                           ('v720', 1280, 720, 2500000)):
        video(d + '/hls/' + name + '.ts', 'libx264', width, height, 30, 1800,
              gradient(width, height, 4), {'preset': 'ultrafast', 'g': '60'},
              container='mpegts')
        open(d + '/hls/' + name + '.m3u8', 'w').write(
            '#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:60\n#EXT-X-PLAYLIST-TYPE:VOD\n'
            '#EXTINF:60.0,\n' + name + '.ts\n#EXT-X-ENDLIST\n')
        master += ('#EXT-X-STREAM-INF:BANDWIDTH=%d,RESOLUTION=%dx%d\n%s.m3u8\n'
                   % (bandwidth, width, height, name))
    open(d + '/hls/master.m3u8', 'w').write(master)

    # NOTE: Two subtitles, a cue per second.
    def time(ms): return '%02d:%02d:%02d,%03d' % (ms // 3600000, ms // 60000 % 60,
                                                  ms // 1000 % 60, ms % 1000)
    for name, label in (('sub-a.srt', 'FIRST'), ('sub-b.srt', 'SECOND')):
        with open(d + '/' + name, 'w', encoding='utf-8') as file:
            for i in range(40):
                file.write('%d\n%s --> %s\n%s %02d\n\n' % (i + 1, time(i * 1000),
                                                           time(i * 1000 + 900), label, i))

    # NOTE: A 1080p image, served as is, and a hub looping the 5 s HEVC file. A hub on an MPEG-TS
    #       file freezes the local player at its loop.
    image = Image.new('RGB', (1920, 1080), (30, 90, 160))
    ImageDraw.Draw(image).text((40, 40), 'SKY image', fill='white')
    image.save(d + '/test-image.png')
    open(d + '/test-hub.vbml', 'w').write(
        '# vbml 1.0.6\n\ntype: hub\n\nsource: '
        + pathlib.Path(d, 'test-hevc10.mkv').absolute().as_uri() + '\n')

    for name in sorted(os.listdir(d)):
        if name.endswith(('.srt', '.m3u8', '.png', '.vbml')) or name == 'hls': continue
        container = av.open(d + '/' + name)
        print(name, round(container.duration / 1e6, 1),
              [s.codec_context.name for s in container.streams])


main()
