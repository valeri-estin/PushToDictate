ARG DISTRO=debian:13-slim
FROM ${DISTRO}
COPY tools/ci/packages.sh /tmp/packages.sh
RUN bash /tmp/packages.sh && mkdir -p /work /home/ci && chown 10001:10001 /work /home/ci
# D-Bus resolves the calling UID even in an isolated test session.
RUN echo "ci:x:10001:" >> /etc/group && echo "ci:x:10001:10001:CI:/home/ci:/bin/bash" >> /etc/passwd
ENV HOME=/home/ci LANG=C.UTF-8
WORKDIR /work
USER 10001:10001
COPY --chown=10001:10001 . .
CMD ["bash", "tools/ci/check.sh"]
