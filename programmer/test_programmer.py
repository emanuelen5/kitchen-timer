import pytest

from programmer import programmer
from programmer.intel_hexfile import PageData, page_size, write_all_pagedata


@pytest.fixture
def last_firmware_path(tmp_path, monkeypatch):
    path = tmp_path / ".last-firmware.hex"
    monkeypatch.setattr(programmer, "last_firmware_path", path)
    return path


def page(offset: int, fill: int) -> PageData:
    return PageData(offset, bytes([fill]) * page_size)


def test_without_a_last_upload_all_pages_have_changed(last_firmware_path):
    pages = [page(0, 0xAA), page(1, 0xBB)]

    assert programmer.pages_changed_since_last_upload(pages) == pages


def test_only_the_pages_that_differ_from_the_last_upload_have_changed(
    last_firmware_path,
):
    write_all_pagedata(last_firmware_path, [page(0, 0xAA), page(1, 0xBB)])

    changed = programmer.pages_changed_since_last_upload(
        [page(0, 0xAA), page(1, 0xCC), page(2, 0xDD)]
    )

    assert changed == [page(1, 0xCC), page(2, 0xDD)]
