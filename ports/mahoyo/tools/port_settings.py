"""Project video settings; do not change the upstream engine defaults."""
import json
from pathlib import Path

PROFILE_PATH = Path(__file__).resolve().parents[1] / 'port-profile.json'


def read_profile():
    profile = json.loads(PROFILE_PATH.read_text(encoding='utf-8'))
    # These are the actual choices accepted by the verified 1.4.0 converter.
    if profile['animation_fps'] not in (6, 8, 12, 15, 20, 24):
        raise ValueError('FPS is not supported by the selected converter')
    if profile['video_mode'] != 'nvl1' or profile['preserve_source_timing'] is not True:
        raise ValueError('Unexpected project playback profile')
    return profile


def converter_video_args():
    profile = read_profile()
    return ['--video-mode', profile['video_mode'], '--video-fps', str(profile['animation_fps'])]
