package io.github.hiagolim11.artlab;

import androidx.core.content.FileProvider;

// FileProvider próprio do "Compartilhar…": uma classe só nossa para não colidir no manifesto com o
// FileProvider que o Qt declara (${applicationId}.qtprovider).
public class ShareFileProvider extends FileProvider
{
}
